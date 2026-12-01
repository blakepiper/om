#define main om_application_main
#include "../src/om.c"
#undef main
#include <assert.h>
int main(void) {
    Canvas c={.width=12,.height=1};
    Tile old[12],frame[12];
    c.previous=old; c.frame=frame;
    for(int x=0;x<12;x++) old[x]=frame[x]=(Tile){.glyph=-1};
    old[1]=frame[1]=(Tile){.glyph=1,.rgb=0x606060};
    old[2]=frame[2]=(Tile){.glyph=-3};
    old[8]=frame[8]=(Tile){.glyph=3,.rgb=0x707070};
    frame[2]=(Tile){.glyph=-1};
    frame[1]=(Tile){.glyph=GLYPH_ASCII_BASE+'C',.rgb=0x808080};
    FILE *out=tmpfile(); assert(out);
    int saved=dup(STDOUT_FILENO); assert(saved>=0);
    fflush(stdout); assert(dup2(fileno(out),STDOUT_FILENO)>=0);
    Options o={.color=24};
    publish_frame(&c,&o,devanagari);
    fflush(stdout); assert(dup2(saved,STDOUT_FILENO)>=0); close(saved);
    rewind(out); char buf[4096]={0}; fread(buf,1,sizeof buf-1,out); fclose(out);
    assert(strstr(buf,"\033[1;2H\033[0;49m\033[2X"));
    assert(strstr(buf,"C"));
    assert(!strstr(buf,"\033[1;9H")); /* unchanged remote glyph */
    assert(!strstr(buf,"\033[2K")); /* no full-row repaint */
    assert(!memcmp(old,frame,sizeof old));
    for (int x=0;x<12;x++) old[x]=frame[x]=(Tile){.glyph=-1};
    frame[0]=(Tile){.glyph=GLYPH_ASCII_BASE+'A',.rgb=0x808080};
    frame[1]=(Tile){.glyph=GLYPH_ASCII_BASE+'B',.rgb=0x808080};
    old[4]=(Tile){.glyph=GLYPH_ASCII_BASE+'X',.rgb=0x808080};
    frame[4]=(Tile){.glyph=GLYPH_ASCII_BASE+'C',.rgb=0x808080};
    frame[7]=(Tile){.glyph=GLYPH_ASCII_BASE+'D',.rgb=0x808080,.bold=true};
    out=tmpfile(); assert(out);
    saved=dup(STDOUT_FILENO); assert(saved>=0);
    assert(dup2(fileno(out),STDOUT_FILENO)>=0);
    publish_frame(&c,&o,devanagari);
    fflush(stdout); assert(dup2(saved,STDOUT_FILENO)>=0); close(saved);
    rewind(out); memset(buf,0,sizeof buf); fread(buf,1,sizeof buf-1,out); fclose(out);
    assert(!strcmp(buf,"\033[1;1H\033[22;38;2;128;128;128mAB"
                       "\033[1;5H\033[0;49m\033[1X\033[22;38;2;128;128;128mC"
                       "\033[1;8H\033[1;38;2;128;128;128mD"));
    /* Quantized colors never cross the known background in either direction. */
    background_known=true; terminal_background=(Color){48,24,60};
    assert(display_color(0x30183c)==0x30183c);
    uint32_t q=display_color(0x321a40);
    assert((q>>16)>=48 && ((q>>8)&255)>=24 && (q&255)>=60);
    /* Stats must be legible as a cluster, not isolated random letters. */
    Tile screen[80*24];
    Canvas stats={.width=80,.height=24,.frame=screen};
    Metrics m={0}; m.valid[MET_CPU]=m.valid[MET_RAM]=true;
    m.values[MET_CPU]=24; m.values[MET_RAM]=41;
    m.valid[MET_BAT]=m.valid[MET_TEMP]=true;
    m.values[MET_BAT]=83; m.values[MET_TEMP]=46;
    Options so={.stats=true,.stats_brightness=.9,.no_mantra=true,.palette=0,.seed=42};
    int previous=-1;
    for (int step=1;step<=5;step++) {
        for (int i=0;i<80*24;i++) screen[i]=(Tile){.glyph=-1};
        draw_stats(&stats,&so,&m,step,0,1);
        int cpu=-1,ram=-1,bat=-1;
        for (int i=0;i<80*24-2;i++) {
            if (screen[i].glyph==GLYPH_ASCII_BASE+'C' &&
                screen[i+1].glyph==GLYPH_ASCII_BASE+'P' &&
                screen[i+2].glyph==GLYPH_ASCII_BASE+'U') cpu=i;
            if (screen[i].glyph==GLYPH_ASCII_BASE+'R' &&
                screen[i+1].glyph==GLYPH_ASCII_BASE+'A' &&
                screen[i+2].glyph==GLYPH_ASCII_BASE+'M') ram=i;
            if (screen[i].glyph==GLYPH_ASCII_BASE+'B' &&
                screen[i+1].glyph==GLYPH_ASCII_BASE+'A' &&
                screen[i+2].glyph==GLYPH_ASCII_BASE+'T') bat=i;
            assert(!(screen[i].glyph==GLYPH_ASCII_BASE+'T' &&
                     screen[i+1].glyph==GLYPH_ASCII_BASE+'E' &&
                     screen[i+2].glyph==GLYPH_ASCII_BASE+'M'));
        }
        assert(cpu>=0 && ram==cpu+80 && bat==ram+80 && screen[cpu].bold);
        assert(cpu!=previous);
        previous=cpu;
    }
    /* Batteryless systems fall back to another available metric, never temp. */
    m.valid[MET_BAT]=false; m.valid[MET_LOAD]=true; m.values[MET_LOAD]=.25;
    for (int i=0;i<80*24;i++) screen[i]=(Tile){.glyph=-1};
    draw_stats(&stats,&so,&m,5,0,1);
    bool load=false;
    for (int i=0;i<80*24-3;i++) {
        if (screen[i].glyph==GLYPH_ASCII_BASE+'L' &&
            screen[i+1].glyph==GLYPH_ASCII_BASE+'O' &&
            screen[i+2].glyph==GLYPH_ASCII_BASE+'A' &&
            screen[i+3].glyph==GLYPH_ASCII_BASE+'D') load=true;
    }
    assert(load);
    stats.mantra_stage=1;
    for (int i=0;i<80*24;i++) screen[i]=(Tile){.glyph=-1};
    draw_stats(&stats,&so,&m,5,0,1);
    for (int i=0;i<80*24;i++) assert(screen[i].glyph==-1);
    puts("dirty renderer and stats checks passed");
    return 0;
}
