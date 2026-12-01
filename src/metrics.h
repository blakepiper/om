/* Linux metrics, sampled independently of the render rate. */
#ifndef OM_METRICS_H
#define OM_METRICS_H
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <glob.h>
#include <math.h>
enum { MET_CPU, MET_RAM, MET_LOAD, MET_TEMP, MET_BAT, MET_RX, MET_TX,
       MET_UPTIME, MET_CLOCK, MET_COUNT };
typedef struct {
    double values[MET_COUNT], next, last, next_hw;
    bool valid[MET_COUNT], cpu_base, net_base;
    uint64_t total, idle, rx, tx;
} Metrics;
static bool cpu_counters(FILE *f,uint64_t *total,uint64_t *idle) {
    unsigned long long u,n,s,i,w=0,irq=0,soft=0,steal=0;
    if (fscanf(f,"cpu %llu %llu %llu %llu %llu %llu %llu %llu",
               &u,&n,&s,&i,&w,&irq,&soft,&steal)<4) return false;
    *idle=i+w; *total=u+n+s+i+w+irq+soft+steal; return true;
}
static bool cpu_delta(uint64_t total,uint64_t idle,uint64_t old_total,
                      uint64_t old_idle,double *v) {
    if (total<=old_total || idle<old_idle || idle-old_idle>total-old_total) return false;
    *v=100.0*(1.0-(double)(idle-old_idle)/(double)(total-old_total)); return true;
}
static bool parse_u64(const char *s,const char **next,uint64_t *out) {
    char *end;
    unsigned long long val=strtoull(s,&end,10);
    if (end==s) return false;
    *out=(uint64_t)val;
    if (next) *next=end;
    return true;
}
static bool memory_percent(FILE *f,double *v) {
    char line[256]; uint64_t total=0,available=0; bool have_total=false,found=false;
    while (fgets(line,sizeof line,f)) {
        if (!have_total && !strncmp(line,"MemTotal:",9)) {
            if (parse_u64(line+9,NULL,&total)) have_total=true;
        } else if (!found && !strncmp(line,"MemAvailable:",13)) {
            if (parse_u64(line+13,NULL,&available)) found=true;
        }
        if (have_total && found) break;
    }
    if (!total || !found || available>total) return false;
    *v=100.0*(double)(total-available)/(double)total; return true;
}
static bool net_counters(FILE *f,uint64_t *rx,uint64_t *tx) {
    char line[512]; bool found=false; *rx=*tx=0;
    while (fgets(line,sizeof line,f)) {
        char *colon=strchr(line,':'); if (!colon) continue;
        *colon=0; char *name=line+strspn(line," \t");
        char *end=colon; while(end>name && (end[-1]==' ' || end[-1]=='\t')) *--end=0;
        if (!strcmp(name,"lo")) continue;
        const char *p=colon+1; uint64_t rx_bytes=0,tx_bytes=0,val=0; bool ok=true;
        for (int i=0;i<9;i++) {
            if (!parse_u64(p,&p,&val)) { ok=false; break; }
            if (i==0) rx_bytes=val; else if (i==8) tx_bytes=val;
        }
        if (!ok) continue;
        *rx+=rx_bytes; *tx+=tx_bytes; found=true;
    }
    return found;
}
static bool metric_number(const char *path,double *v) {
    FILE *f=fopen(path,"r"); if (!f) return false;
    bool ok=fscanf(f,"%lf",v)==1 && isfinite(*v); fclose(f); return ok;
}
static bool metric_string(const char *path,char *buf,size_t size) {
    FILE *f=fopen(path,"r"); if (!f) return false;
    bool ok=fgets(buf,(int)size,f)!=NULL; fclose(f);
    if (ok) buf[strcspn(buf,"\r\n")]=0;
    return ok;
}
static void metrics_hardware(Metrics *m) {
    glob_t g={0}; char path[512],name[80]; double v;
    m->valid[MET_TEMP]=m->valid[MET_BAT]=false;
    if (glob("/sys/class/hwmon/hwmon*/name",0,NULL,&g)==0) {
        for (size_t i=0;i<g.gl_pathc;i++) {
            const char *p=g.gl_pathv[i];
            if (!metric_string(p,name,sizeof name) ||
                (strcmp(name,"coretemp") && strcmp(name,"k10temp") &&
                 strcmp(name,"zenpower") && strcmp(name,"cpu_thermal"))) continue;
            size_t n=strlen(p)-4;
            if (n+strlen("temp1_input")>=sizeof path) continue;
            memcpy(path,p,n); strcpy(path+n,"temp1_input");
            if (metric_number(path,&v) && v>=-20000 && v<=150000) {
                v/=1000;
                if (!m->valid[MET_TEMP] || v>m->values[MET_TEMP]) m->values[MET_TEMP]=v;
                m->valid[MET_TEMP]=true;
            }
        }
    }
    globfree(&g); memset(&g,0,sizeof g);
    if (glob("/sys/class/power_supply/*/type",0,NULL,&g)==0) {
        double sum=0; unsigned count=0;
        for (size_t i=0;i<g.gl_pathc;i++) {
            const char *p=g.gl_pathv[i];
            if (!metric_string(p,name,sizeof name) || strcmp(name,"Battery")) continue;
            size_t n=strlen(p)-4;
            if (n+strlen("capacity")>=sizeof path) continue;
            memcpy(path,p,n); strcpy(path+n,"capacity");
            if (metric_number(path,&v) && v>=0 && v<=100) { sum+=v; count++; }
        }
        if (count) { m->values[MET_BAT]=sum/count; m->valid[MET_BAT]=true; }
    }
    globfree(&g);
}
static void metrics_reset(Metrics *m) { memset(m,0,sizeof *m); }
static void metrics_update(Metrics *m,double now) {
    if (now<m->next) return;
    double elapsed=now-m->last; m->next=now+1; m->last=now;
    uint64_t total,idle,rx,tx; FILE *f;
    m->valid[MET_CPU]=false;
    f=fopen("/proc/stat","r");
    if (f) {
        if (cpu_counters(f,&total,&idle)) {
            m->valid[MET_CPU]=m->cpu_base && elapsed<=5 &&
                cpu_delta(total,idle,m->total,m->idle,&m->values[MET_CPU]);
            m->total=total; m->idle=idle; m->cpu_base=true;
        } else m->cpu_base=false;
        fclose(f);
    } else m->cpu_base=false;
    f=fopen("/proc/meminfo","r");
    m->valid[MET_RAM]=f && memory_percent(f,&m->values[MET_RAM]); if (f) fclose(f);
    m->valid[MET_LOAD]=metric_number("/proc/loadavg",&m->values[MET_LOAD]);
    m->valid[MET_UPTIME]=metric_number("/proc/uptime",&m->values[MET_UPTIME]);
    m->valid[MET_RX]=m->valid[MET_TX]=false;
    f=fopen("/proc/net/dev","r");
    if (f) {
        if (net_counters(f,&rx,&tx)) {
            if (m->net_base && elapsed>0 && elapsed<=5 && rx>=m->rx && tx>=m->tx) {
                m->values[MET_RX]=(double)(rx-m->rx)/elapsed;
                m->values[MET_TX]=(double)(tx-m->tx)/elapsed;
                m->valid[MET_RX]=m->valid[MET_TX]=true;
            }
            m->rx=rx; m->tx=tx; m->net_base=true;
        } else m->net_base=false;
        fclose(f);
    } else m->net_base=false;
    if (now>=m->next_hw) { metrics_hardware(m); m->next_hw=now+10; }
    time_t wall=time(NULL); struct tm local;
    m->valid[MET_CLOCK]=localtime_r(&wall,&local)!=NULL;
    if (m->valid[MET_CLOCK]) m->values[MET_CLOCK]=local.tm_hour*60+local.tm_min;
}
static void metric_format(const Metrics *m,int id,char *buf,size_t size) {
    double v=m->values[id];
    switch(id) {
    case MET_CPU: snprintf(buf,size,"CPU %.0f%%",v); break;
    case MET_RAM: snprintf(buf,size,"RAM %.0f%%",v); break;
    case MET_LOAD: snprintf(buf,size,"LOAD %.2f",v); break;
    case MET_TEMP: snprintf(buf,size,"TEMP %.0f C",v); break;
    case MET_BAT: snprintf(buf,size,"BAT %.0f%%",v); break;
    case MET_RX: case MET_TX:
        snprintf(buf,size,"%s %.1f %s/s",id==MET_RX?"RX":"TX",
                 v>=1048576?v/1048576:v/1024,v>=1048576?"MiB":"KiB"); break;
    case MET_UPTIME: snprintf(buf,size,"UP %.0f h",floor(v/3600)); break;
    case MET_CLOCK: snprintf(buf,size,"%02d:%02d",(int)v/60,(int)v%60); break;
    default: *buf=0;
    }
}
#endif
