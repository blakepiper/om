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
    /* Quantized colors never cross the known background in either direction. */
    background_known=true; terminal_background=(Color){48,24,60};
    assert(display_color(0x30183c)==0x30183c);
    uint32_t q=display_color(0x321a40);
    assert((q>>16)>=48 && ((q>>8)&255)>=24 && (q&255)>=60);
    puts("dirty renderer checks passed");
    return 0;
}
