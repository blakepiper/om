#define _POSIX_C_SOURCE 200809L
#include "../src/metrics.h"
#include <assert.h>
static FILE *fixture(const char *s) {
    FILE *f=tmpfile(); assert(f); fputs(s,f); rewind(f); return f;
}
int main(void) {
    uint64_t total,idle,rx,tx; double v;
    FILE *f=fixture("cpu 100 20 30 200 10 5 5 0 99 99\n");
    assert(cpu_counters(f,&total,&idle)); fclose(f);
    assert(total==370 && idle==210);
    assert(cpu_delta(470,260,total,idle,&v) && fabs(v-50)<.001);
    assert(!cpu_delta(100,10,total,idle,&v));
    assert(!cpu_delta(470,400,total,idle,&v));
    f=fixture("MemTotal: 1000 kB\nMemFree: 10 kB\nMemAvailable: 750 kB\n");
    assert(memory_percent(f,&v) && fabs(v-25)<.001); fclose(f);
    f=fixture("MemTotal: 1000 kB\n"); assert(!memory_percent(f,&v)); fclose(f);
    f=fixture(" lo: 100 0 0 0 0 0 0 0 100 0\n eth0: 1024 0 0 0 0 0 0 0 2048 0\n");
    assert(net_counters(f,&rx,&tx) && rx==1024 && tx==2048); fclose(f);
    Metrics m={0}; char buf[64]; m.values[MET_CPU]=24;
    metric_format(&m,MET_CPU,buf,sizeof buf); assert(!strcmp(buf,"CPU 24%"));
    metrics_update(&m,1); metrics_reset(&m); assert(!m.cpu_base && !m.valid[MET_CPU]);
    puts("metrics checks passed"); return 0;
}
