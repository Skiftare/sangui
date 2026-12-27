// SPDX-License-Identifier: WTFPL
#define _POSIX_C_SOURCE 200809L
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct proc {
    int pid, parent, selected;
    uint64_t ticks, start;
};
struct roots { int pid; uint64_t start; };
static struct roots roots[64];
static size_t root_count;
static struct proc *procs;
static size_t count, capacity;
static struct proc *previous;
static size_t previous_count;
// metric slots: RSS, PSS, count, RSS missing, PSS missing, CPU ticks, stable,
// missing roots, vanished/reused members.
static uint64_t metrics[9];

// stat comm is parenthesized and may contain ')' or spaces: use final ')'.
// Fields after comm start with field 3 (state).
static int parse_stat(const char *line, struct proc *p) {
    const char *end = strrchr(line, ')');
    if (!end || end[1] != ' ') return 0;
    char state;
    unsigned long long user, system, start;
    int parent;
    // 3: state, 4: ppid, 5..13: skip, 14..15: ticks, 16..21: skip, 22: start
    if (sscanf(end + 1, " %c %d %*s %*s %*s %*s %*s %*s %*s %*s %*s %llu %llu %*s %*s %*s %*s %*s %*s %llu",
        &state, &parent, &user, &system, &start) != 5) return 0;
    if (user > UINT64_MAX - system || parent < 0 || state == 'Z' || state == 'X') return 0;
    p->parent = parent; p->ticks = user + system; p->start = start;
    return 1;
}
static int read_stat(int pid, struct proc *p) {
    char path[80], line[4096];
    snprintf(path, sizeof(path), "/proc/%d/stat", pid);
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    size_t n = fread(line, 1, sizeof(line)-1, f);
    int ok = !ferror(f);
    fclose(f);
    if (!ok || n == sizeof(line)-1) return 0;
    line[n] = 0;
    *p = (struct proc){.pid=pid};
    return parse_stat(line, p);
}
// -1 means unavailable; never silently convert missing memory to zero.
static int64_t metric_line(const char *line, const char *key) {
    size_t k=strlen(key);
    if(strncmp(line,key,k)!=0)return -1;
    long long value;
    char unit[8];
    if(sscanf(line+k,"%lld %7s",&value,unit)!=2 || value<0 || strcmp(unit,"kB"))return -1;
    return value;
}
static void read_memory(int pid, int64_t *rss, int64_t *pss) {
    char path[80], line[256];
    *rss=-1; *pss=-1;
    snprintf(path,sizeof(path),"/proc/%d/smaps_rollup",pid);
    FILE *f=fopen(path,"r");
    if(f) {
        while(fgets(line,sizeof(line),f)) {
            if(!strncmp(line,"Rss:",4))*rss=metric_line(line,"Rss:");
            if(!strncmp(line,"Pss:",4))*pss=metric_line(line,"Pss:");
        }
        if(ferror(f)){*rss=-1;*pss=-1;}
        fclose(f);
    }
    if(*rss<0) {
        snprintf(path,sizeof(path),"/proc/%d/status",pid);
        f=fopen(path,"r");
        if(!f)return;
        while(fgets(line,sizeof(line),f)) {
            if(!strncmp(line,"VmRSS:",6)){*rss=metric_line(line,"VmRSS:");break;}
        }
        if(ferror(f))*rss=-1;
        fclose(f);
    }
}
int32_t bench_add_root(int32_t pid) {
    struct proc p;
    if (pid <= 1 || pid == getpid() || root_count == 64 || !read_stat(pid, &p)) return 0;
    for (size_t i=0; i<root_count; ++i) if (roots[i].pid==pid) return 0;
    roots[root_count++] = (struct roots){pid, p.start};
    return 1;
}
static int cmp_proc(const void *a, const void *b) {
    const struct proc *x=a, *y=b;
    return (x->pid > y->pid) - (x->pid < y->pid);
}
static struct proc *find(int pid) {
    struct proc key={.pid=pid};
    return bsearch(&key, procs, count, sizeof(*procs), cmp_proc);
}
static int append(struct proc p) {
    if (count==capacity) {
        size_t next=capacity ? capacity*2 : 256;
        if (next > SIZE_MAX/sizeof(*procs)) return 0;
        struct proc *n=realloc(procs,next*sizeof(*procs));
        if (!n) return 0;
        procs=n;capacity=next;
    }
    procs[count++]=p;return 1;
}
static int same_members(const struct proc *a, size_t na, const struct proc *b, size_t nb) {
    if (na!=nb || na==0) return 0;
    for (size_t i=0;i<na;++i)
        if(a[i].pid!=b[i].pid || a[i].start!=b[i].start || a[i].ticks>b[i].ticks) return 0;
    return 1;
}
int32_t bench_snapshot(void) {
    memset(metrics,0,sizeof(metrics)); count=0;
    DIR *d=opendir("/proc");
    if (!d) return 0;
    int ok=1;
    for (;;) {
        errno=0;
        struct dirent *e=readdir(d);
        if (!e) { if(errno)ok=0; break; }
        char *end;
        long n=strtol(e->d_name,&end,10);
        if (*end || n<=0 || n>INT_MAX) continue;
        struct proc p;
        if (read_stat((int)n,&p) && !append(p)) {ok=0;break;}
    }
    closedir(d);
    if (!ok || count==0) return 0;
    qsort(procs,count,sizeof(*procs),cmp_proc);
    for(size_t i=0;i<root_count;++i) {
        struct proc *p=find(roots[i].pid);
        if(!p || p->start!=roots[i].start) ++metrics[7];
        else p->selected=1;
    }
    // A PID tree may contain overlaps between supplied roots; count each process once.
    int changed;
    do {
        changed=0;
        for(size_t i=0;i<count;++i) if(!procs[i].selected) {
            struct proc *parent=find(procs[i].parent);
            if(parent && parent->selected && parent->start<=procs[i].start) {
                procs[i].selected=1; changed=1;
            }
        }
    } while(changed);
    size_t selected=0;
    for(size_t i=0;i<count;++i) if(procs[i].selected) {
        struct proc p=procs[i], check;
        // Benchmark itself must never be measured as a descendant.
        if (p.pid==getpid()) return 0;
        int64_t rss,pss;
        read_memory(p.pid,&rss,&pss);
        // Detect races around smaps reads, including PID reuse.
        if(!read_stat(p.pid,&check) || check.start!=p.start) {
            ++metrics[8];continue;
        }
        p.ticks=check.ticks;
        if(rss<0) ++metrics[3]; else metrics[0]+=(uint64_t)rss;
        if(pss<0) ++metrics[4]; else metrics[1]+=(uint64_t)pss;
        ++metrics[2];metrics[5]+=p.ticks;
        procs[selected++]=p;
    }
    metrics[6]=same_members(previous,previous_count,procs,selected);
    struct proc *next=NULL;
    if(selected) {
        next=malloc(selected*sizeof(*next));
        if(!next)return 0;
        memcpy(next,procs,selected*sizeof(*next));
    }
    free(previous);previous=next;previous_count=selected;
    return 1;
}
uint64_t bench_metric(int32_t index) {
    return index>=0 && index<9 ? metrics[index] : 0;
}
int32_t bench_parse_pid(const uint8_t *txt, uint64_t len) {
    if(!len || len>10)return 0;
    uint64_t n=0;
    for(uint64_t i=0;i<len;++i) {
        if(txt[i]<'0'||txt[i]>'9')return 0;
        n=n*10+(unsigned)(txt[i]-'0');
    }
    return n<=INT_MAX ? (int32_t)n : 0;
}
uint64_t bench_ticks_per_second(void) {
    long n=sysconf(_SC_CLK_TCK);
    return n>0 ? (uint64_t)n : 0;
}
#ifdef BENCH_TEST
#include <assert.h>
int main(void) {
    struct proc p={0};
    assert(parse_stat("123 (space ) name) S 42 1 2 3 4 5 6 7 8 9 10 20 1 2 3 4 5 6 100 0",&p));
    assert(p.parent==42 && p.ticks==30 && p.start==100);
    assert(!parse_stat("123 (broken) S 42",&p));
    struct proc a[]={{.pid=7,.start=11,.ticks=2}},b[]={{.pid=7,.start=11,.ticks=6}};
    assert(same_members(a,1,b,1)); assert(!same_members(a,1,b,0));
    b[0].start=12; assert(!same_members(a,1,b,1)); b[0].start=11;
    b[0].ticks=1;assert(!same_members(a,1,b,1));
    assert(bench_parse_pid((const uint8_t*)"123",3)==123);
    assert(bench_parse_pid((const uint8_t*)"-1",2)==0);
    assert(metric_line("Pss: 0 kB","Pss:")==0);
    assert(metric_line("Pss: 1024 kB","Pss:")==1024);
    assert(metric_line("Pss_Anon: 1024 kB","Pss:")==-1);
    assert(metric_line("Pss: -1 kB","Pss:")==-1);
    assert(metric_line("Pss: 44 MB","Pss:")==-1);
    assert(metric_line("Pss: unavailable","Pss:")==-1);
    puts("proc fixture tests passed");
}
#endif
