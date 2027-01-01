#include "classic.h"
static const __code uint8_t segments[]={63,6,91,79,102,109,125,7,127,111,64};
// Save the same time snapshot across the two SPI transfers.
static uint8_t display_hour;
#ifdef CANVAS
static uint8_t moving;
static uint8_t picture_only(void) { return custom && active[13]==128; }
static uint8_t month_mode(void) { return custom?(active[13]&24):0; }
static uint8_t glyph_y;
static void place_dot(uint8_t x,uint8_t y){
    const __xdata uint8_t *g=moving?active+10:geom;
    uint8_t s=g[2]&63,r=g[2]>>6;
    if(s<4||s>14)return;
    uint16_t a=(uint16_t)x*s,b=(uint16_t)y*s;
    uint16_t u=a>>3,v=b>>3,i=u;
    do{
        uint16_t j=v;
        do{
            uint16_t px=g[0],py=g[1];
            if(r==0){px+=i;py+=j;}
            if(r==1){px-=j;py+=i;}
            if(r==2){px-=i;py-=j;}
            if(r==3){px+=j;py-=i;}
            if(px<212&&py<104)frame[px*13+12-(py>>3)]|=1u<<(py&7);
        }while(++j<((b+s)>>3));
    }while(++i<((a+s)>>3));
}
// Keep dynamic ink three pixels inside the original top edge when possible.
static uint8_t time_y(void) {
    uint8_t y=active[11];
    if(y==16 && (active[12]==255 || active[12]<y || active[12]>=y+43)) y+=3;
    return y;
}
#endif
static void dot(uint8_t x,uint8_t y) {
#ifdef CANVAS
    if(free_layout()){place_dot(x-(moving?7:6),y-(moving?19:0));return;}
    if(moving) {
        if(month_mode()==16) {
            if(x>=74) { x=x-74+5; y=y-19+59; }
            else { x=x-7+5; y=y-19+17; }
        } else if(custom) { x=x-7+active[10]; y=y-19+time_y(); }
    }
#endif
    // Both planes use zero for paper and one for pigment.
    frame[(uint16_t)x*13+12-(y>>3)] |= 1u<<(y&7);
}
static void bar(uint8_t x,uint8_t y,uint8_t w,uint8_t h) {
    uint8_t i,j;
    for(i=0;i<w;i++) for(j=0;j<h;j++) dot(x+i,y+j);
}
static void digit(uint8_t x,uint8_t d) {
    uint8_t m=segments[valid?d:10];
#ifdef CANVAS
    if(custom && (active[13]&2)) {
        if(m&1) bar(x+2,19,20,2);
        if(m&2) bar(x+22,21,2,17);
        if(m&4) bar(x+22,40,2,17);
        if(m&8) bar(x+2,57,20,2);
        if(m&16) bar(x,40,2,17);
        if(m&32) bar(x,21,2,17);
        if(m&64) bar(x+2,38,20,2);
        return;
    }
#endif
    if(m&1)  bar(x+4,19,16,4);
    if(m&2)  bar(x+20,23,4,14);
    if(m&4)  bar(x+20,41,4,14);
    if(m&8)  bar(x+4,55,16,4);
    if(m&16) bar(x,41,4,14);
    if(m&32) bar(x,23,4,14);
    if(m&64) bar(x+4,37,16,4);
}
static void clear_plane(void) {
    uint16_t i;
    for(i=0;i<sizeof(frame);i++) frame[i]=0;
}
static void card(uint8_t bottom) {
    uint8_t x,y,w=bottom?200:64,h=bottom?36:45;
    uint16_t i=bottom?360:0;
    for(y=0;y<h;y++) for(x=0;x<w;x+=8) {
        uint8_t v=initial[i++],b;
        for(b=0;b<8;b++,v<<=1)
            if(v&128) dot((bottom?6:144)+x+b,(bottom?67:16)+y);
    }
}
static void caption(void) {
    uint8_t x,y;
    uint16_t i=0;
    for(y=0;y<28;y++) for(x=0;x<200;x+=8) {
        uint8_t v=note[i++],b;
        for(b=0;b<8;b++,v<<=1) if(v&128) dot(6+x+b,71+y);
    }
}
static uint8_t left;
static void glyph(uint8_t id) {
    uint8_t x,y,w=(id<10||id>=21)?9:14;
    for(y=0;y<15;y++) {
        uint16_t bits=calendar_font[15u*id+y];
        for(x=0;x<w;x++) if(bits&(8192u>>x)) dot(left+x,
#ifdef CANVAS
                glyph_y+y
#else
                2+y
#endif
            );
    }
    left+=w;
}
static void number(uint8_t n) {
    if(n>=10) glyph(n/10);
    glyph(n%10);
}
#ifdef CANVAS
static uint8_t cal_month,cal_dom,cal_wday;
#endif
static void calendar(uint16_t days) {
    uint8_t weekday=(days+4u)%7,year=0,month=1;
    uint16_t n;
    static const __code uint8_t lengths[]={31,28,31,30,31,30,31,31,30,31,30,31};
    if(!days || days>47481u) return;
    while(days>=(n=365u+((year&3)==2))) { days-=n; ++year; }
    while(days>=(n=lengths[month-1]+(month==2 && (year&3)==2))) { days-=n; ++month; }
#ifdef CANVAS
    cal_month=month; cal_dom=days+1; cal_wday=weekday;
#endif
    left=6;
    number(20); glyph((year-30)/10); glyph((year-30)%10); glyph(10);
    number(month); glyph(11); number(days+1); glyph(12);
    left+=4; glyph(13); glyph(14); glyph(weekday?14+weekday:12);
}
#ifdef CANVAS
#include "features.h"
#include "sky.h"
static uint8_t canvas_error;
static void background(uint8_t color) {
    uint8_t x,y;
    if(picture_only()||free_layout()){
        if(!canvas_plane(color)) {clear_plane();canvas_error=1;}
        if(!color && free_layout() && geom[2] && valid && today>=10957u){
            glyph_y=0;calendar(today);
        }
        return;
    }
    glyph_y=active[12];
    if(month_mode()) {
        clear_plane();
        if(!color) {
            // Calendar headers are drawn by month_grid.
            if((active[13]&64) && month_mode()==8 && temperature<=-10 && temperature!=-128){
                left=175;glyph(21);number(-temperature);glyph(22);
            }else thermometer();
        }
        if(active[13]&64){
            TAG=1;delay(4);
            if(nor_open())almanac(color);else canvas_error=1;
            nor_sleep();TAG=0;
        }else month_grid(color);
        return;
    }
    if(!canvas_plane(color)) { clear_plane(); canvas_error=1; return; }
    for(x=active[10];x<active[10]+119;x++)
        for(y=active[11];y<time_y()+40;y++) frame[13u*x+12-(y>>3)]&=~(1u<<(y&7));
    if(active[12]!=255) {
        for(x=0;x<212;x++) for(y=active[12];y<active[12]+15;y++)
            frame[13u*x+12-(y>>3)]&=~(1u<<(y&7));
        if(!color && valid && today>=10957u) calendar(today);
    }
    if(!(active[13]&32) && (active[11]>=16 || active[10]+119<=166)) {
        for(x=166;x<212;x++) for(y=0;y<15;y++)
            frame[13u*x+12-(y>>3)]&=~(1u<<(y&7));
        glyph_y=0;
        if(!color) thermometer();
    }
}
#endif
static void render(uint8_t h,uint8_t m) {
    display_hour=h;
#ifdef CANVAS
    sky_hour=h;canvas_error=0;
    sample_temperature();
    glyph_y=0;
    if(custom && (active[13]&4)) { h=h%12; if(!h) h=12; display_hour=h; }
    if(custom) {
        background(0);
        if(picture_only() || month_mode()==8) return;
        moving=1;
        if(!(active[13]&1)) { digit(7,h/10); digit(35,h%10); }
        digit(74,m/10); digit(102,m%10);
        if(!month_mode() || month_mode()==24) { bar(65,29,4,4); bar(65,45,4,4); }
        moving=0;
        return;
    }
#endif
    clear_plane();
    if(valid && today>=10957u) calendar(today);
#ifdef CANVAS
    thermometer();
    moving=1;
#endif
    digit(74,m/10); digit(102,m%10);
    bar(65,29,4,4); bar(65,45,4,4);
#ifdef CANVAS
    moving=0;
#endif
    card(0);
    if(!seen_packet) card(1);
    else if(!red) caption();
}
static void render_red(void) {
#ifdef CANVAS
    if(custom) {
        background(1);
        if(picture_only() || month_mode()==8) return;
        moving=1;
        if(active[13]&1) { digit(7,display_hour/10); digit(35,display_hour%10); }
        moving=0;
        return;
    }
    moving=1;
#endif
    clear_plane();
    digit(7,display_hour/10); digit(35,display_hour%10);
#ifdef CANVAS
    moving=0;
#endif
#ifdef FAST_CLOCK
    bar(6,64,200,2); // Keep red outside byte-aligned minute scan.
#else
    bar(6,62,200,2);
#endif
    if(seen_packet && red) caption();
}
