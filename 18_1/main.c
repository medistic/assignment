#include "hash.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <inttypes.h>
#include <limits.h>

#define ROUNDS 5
#define PER_ROUND 1000000UL
static volatile uint64_t sink;

static int verify(const HashTable *t, const Student a[N]) {
    size_t probes, count=0;
    for (size_t i=0;i<t->capacity;++i) if(t->slots[i]) ++count;
    if(count!=N) return 0;
    for(size_t i=0;i<N;++i)
        if(hash_search(t,a[i].id,&probes)!=&a[i]) return 0;
    /* Find an absent ID and verify unsuccessful lookup. */
    uint32_t missing=0;
    for (;;) {
        size_t i=0;
        while(i<N && a[i].id!=missing) ++i;
        if(i==N) break;
        ++missing;
    }
    return hash_search(t,missing,&probes)==NULL;
}
static double bench(const HashTable *t, const Student sorted[N], uint32_t key, int use_hash) {
    size_t probes;
    uint64_t checksum=0;
    clock_t begin=clock();
    for(unsigned long i=0;i<PER_ROUND;++i) {
        const Student *p=use_hash ? hash_search(t,key,&probes) : binary_search(sorted,N,key,&probes);
        if(p) checksum += p->id + probes;
    }
    clock_t end=clock();
    sink += checksum;
    if(begin==(clock_t)-1 || end==(clock_t)-1) return -1;
    return (double)(end-begin)/CLOCKS_PER_SEC;
}
int main(int argc,char **argv) {
    Student a[N], sorted[N];
    HashTable t, division;
    const char *path=argc>1?argv[1]:"students.csv";
    unsigned seed=20261203u;
    if(argc>2) seed=(unsigned)strtoul(argv[2],NULL,10);
    if(!load_students(path,a)) return EXIT_FAILURE;
    printf("Students: %d (unique IDs)\nInput: %s\nSeed: %u\n\n",N,path,seed);
    puts("[Experiment 1] Prime vs Non-Prime (Division)");
    puts("Case Type       m    s Capacity    Load% Collisions MaxProbe");
    const size_t cases[][3]={{101,100,2},{53,52,4},{199,200,1}};
    for(size_t i=0;i<sizeof cases/sizeof cases[0];++i){
        for(size_t j=0;j<2;++j){
            if(!build_table(&t,a,cases[i][j],cases[i][2],DIVISION)||!verify(&t,a)) return EXIT_FAILURE;
            printf("%zu    %-9s %3zu  %3zu %8zu %8.2f %10zu %8zu\n",i+1,j?"Non-Prime":"Prime",t.m,t.s,t.capacity,100.0*N/t.capacity,t.collisions,t.max_probe);
        }
    }
    puts("\n[Experiment 2] Hash Functions (m=101, s=2, capacity=202)");
    puts("Method       Collisions MaxProbe EmptyBuckets UsedBuckets MaxHomeCount SumSquared");
    const char *names[]={"Division","Mid-Square","Folding"};
    size_t density[3][101];
    for(int j=0;j<3;++j){
        if(!build_table(&t,a,101,2,(Method)j)||!verify(&t,a)) return EXIT_FAILURE;
        size_t empty=0,max=0,sq=0;
        for(size_t i=0;i<t.m;++i){
            size_t d=t.density[i]; density[j][i]=d;
            empty+=d==0; if(d>max)max=d; sq+=d*d;
        }
        printf("%-12s %10zu %8zu %12zu %11zu %12zu %10zu\n",names[j],t.collisions,t.max_probe,empty,t.m-empty,max,sq);
        if(j==0) division=t;
    }
    puts("\nHome bucket distribution (before probing)");
    puts("Bucket Division Mid-Square Folding");
    for(size_t i=0;i<101;++i) printf("%6zu %8zu %10zu %7zu\n",i,density[0][i],density[1][i],density[2][i]);
    memcpy(sorted,a,sizeof a); qsort(sorted,N,sizeof sorted[0],compare_id);
    size_t probes;
    for(size_t i=0;i<N;++i){
        const Student *p=binary_search(sorted,N,a[i].id,&probes);
        if(!p || p->id!=a[i].id || p->total!=a[i].total || strcmp(p->name,a[i].name)) return EXIT_FAILURE;
    }
    srand(seed);
    uint32_t key=a[(unsigned)rand()%N].id;
    size_t hp,bp;
    const Student *h=hash_search(&division,key,&hp), *b=binary_search(sorted,N,key,&bp);
    if(!h||!b||h->id!=b->id) return EXIT_FAILURE;
    puts("\n[Experiment 3] Search Performance (Division, m=101, s=2)");
    printf("Search key: %" PRIu32 "\nSearches per method: %lu (%d rounds)\n",key,ROUNDS*PER_ROUND,ROUNDS);
    printf("Hash result: "); print_student(h);
    printf("Binary result: "); print_student(b);
    printf("Hash slot probes: %zu | Binary key probes: %zu\n",hp,bp);
    double ht=0,bt=0;
    for(int r=0;r<ROUNDS;++r){
        double x,y;
        if(r%2==0){x=bench(&division,sorted,key,1);y=bench(&division,sorted,key,0);}
        else {y=bench(&division,sorted,key,0);x=bench(&division,sorted,key,1);}
        if(x<0||y<0)return EXIT_FAILURE;
        ht+=x;bt+=y;
    }
    puts("Method         Total CPU time (s) Average time (ns)");
    printf("Hash Search    %18.9f %17.3f\n",ht,ht*1e9/(ROUNDS*PER_ROUND));
    printf("Binary Search  %18.9f %17.3f\n",bt,bt*1e9/(ROUNDS*PER_ROUND));
    puts("Validation: all 100 IDs found in every table and sorted array; missing-key hash checks passed.");
    return EXIT_SUCCESS;
}
