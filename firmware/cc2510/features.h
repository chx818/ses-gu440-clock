#ifdef RFRTX023L
static int8_t temperature;
static void sample_temperature(void){
    int t=((R(0x40004088)&2047)+1)/4-273;
    temperature=t>=-40 && t<=85?t:-128;
}
#elif defined(MOCK_NOR)
static int8_t temperature=21;
static void sample_temperature(void) {}
#else
static int8_t temperature;
static void sample_temperature(void) {
    uint16_t sum=0,raw;
    uint8_t i;
    int16_t t;
    // TI SWRS055G table 17. 1.25 V reference, signed 12-bit sample.
    temperature=-128;
    for(i=0;i<9;i++) {
        raw=ADCH;
        ADCCON3=0x3e;
        delay(1);
        if(!(ADCCON1&128)) return;
        raw=ADCL; raw|=(uint16_t)ADCH<<8;
        if(raw&0x8000) return;
        if(i) sum+=raw>>4;
    }
    raw=(sum+4)/8;
    logbuf[8]=raw>>8; logbuf[9]=raw;
    t=((int32_t)raw*125000L-75000L*2047L)/497421L;
    if(t>=-40 && t<=85) temperature=(int8_t)t;
}
#endif
static void thermometer(void) {
    uint8_t a;
    if(temperature==-128) return;
    a=temperature<0?-temperature:temperature;
    left=211-9*(3+(a>=10)+(temperature<0));
    if(temperature<0) glyph(21);
    number(a); glyph(22); glyph(23);
}
static const __code uint8_t tiny[]={7,5,5,5,7,2,6,2,2,7,7,1,7,4,7,7,1,7,1,7,5,5,7,1,1,
    7,4,7,1,7,7,4,7,5,7,7,1,1,1,1,7,5,7,5,7,7,5,7,1,7};
static void small_digit(uint8_t n,uint8_t x,uint8_t y) {
    uint8_t i,j;
    for(i=0;i<5;i++) for(j=0;j<3;j++)
        if(tiny[n*5+i]&(4>>j)) bar(x+2*j,y+2*i,2,2);
}
#include "lunar.h"
static void sky_seek(uint16_t off){
#ifndef RFRTX023L
    if(word(active+6)==2){nor_begin(SKY_CACHE+off);return;}
#endif
    nor_begin(slot+DATA_START+off);
}
static uint8_t festival;
static uint16_t moon_index;
static uint8_t moon_day;
static uint16_t side_addr;
static void side_char(uint8_t id,uint8_t x,uint8_t y,uint8_t invert) {
    uint8_t i,j;
    if(id==128)nor_begin(side_addr);
    else if(id>=57)sky_seek(FONT_OFF+24u*(id-57));
    for(j=0;j<12;j++) {
        uint16_t bits;
        if(id<57)bits=side_font[12u*id+j];
        else {bits=(uint16_t)nor_get()<<8;bits|=nor_get();}
        for(i=0;i<12;i++) if((!!(bits&(32768u>>i)))!=invert) dot(x+i,y+j);
    }
    if(id>=57)nor_end();
}
static void pair_digits(uint8_t v,uint8_t x,uint8_t y) {
    small_digit(v/10,x,y); small_digit(v%10,x+8,y);
}
// Week belongs to the year of its Thursday. First Thursday is Jan 1..7.
static uint8_t iso_week(uint16_t days) {
    uint16_t th=days+3u-(days+3u)%7;
    uint8_t year=0;
    uint16_t n;
    while(th>=(n=365u+((year&3)==2))) { th-=n; ++year; }
    return th/7+1;
}
// The first table entry is the eleventh lunar month of 1999.
// Count regular first months, including the one containing the requested day.
static uint8_t lunar_cycle(uint16_t days,uint8_t draw) {
    uint16_t index;
    uint8_t v,m,d,cycle=15; // 1999 = Ji Mao
    days-=LUNAR_START;
    for(index=0;index<sizeof(lunations);index++) {
        v=lunations[index];
        if((v&31)==1 && ++cycle==60) cycle=0;
        if(days<29+(v>>5)) break;
        days-=29+(v>>5);
    }
    if(!draw || index==sizeof(lunations)) return cycle;
    m=v&15; d=days+1;
    moon_index=index;moon_day=d;
    festival=255;
    if(!(v&16)){
        static const __code uint8_t md[]={1,1,1,15,5,5,7,7,8,15,9,9,12,8};
        for(uint8_t j=0;j<14;j+=2)if(md[j]==m && md[j+1]==d)festival=j;
        if(m==12 && d==29+(v>>5))festival=14;
    }
    uint8_t x=draw==2?6:150,y=draw==2?66:65;
    if(v&16) side_char(14,x,y,0);
    else if(draw==2)x=0;
    side_char(m==1?11:m==11?12:m==12?13:m,x+12,y,0);
    side_char(15,x+24,y,0);
    side_char(d<=10?16:d==20?2:d==30?3:d<20?10:17,x+36,y,0);
    side_char(d%10?d%10:10,x+48,y,0);
    return cycle;
}
static const __code uint8_t month_days[]={31,28,31,30,31,30,31,31,30,31,30,31};
static void month_grid(uint8_t color) {
    uint16_t date=today,d=date,n;
    uint8_t year=0,month=1,first,k,x,y,wide=month_mode()==8;
    uint8_t origin=wide?1:65;
    if(!valid || d<10957u || d>47481u) return;
    while(d>=(n=365u+((year&3)==2))) { d-=n; ++year; }
    while(d>=(n=month_days[month-1]+(month==2 && (year&3)==2))) { d-=n; ++month; }
    first=(date-d+4u)%7;
    cal_month=month; cal_dom=d+1; cal_wday=(date+4u)%7;
    if(wide && (active[13]&64)){
        if(color){ if(month>=10)small_digit(1,149,3);small_digit(month%10,156,3);side_char(15,163,2,0); }
    }else if(wide){
        if(!color){
            uint8_t cycle=lunar_cycle(date,1);
            bar(148,0,1,104);
            bar(154,16,55,1); bar(154,47,55,1); bar(154,81,55,1);
            side_char(23+cycle%10,157,33,0); side_char(33+cycle%12,169,33,0);
            side_char(45+cycle%12,181,33,0); side_char(20,193,33,0);
        }else{
            glyph_y=17; left=157; number(20); glyph((year-30)/10); glyph((year-30)%10);
            side_char(20,193,19,0);
            glyph_y=49; left=month>=10?165:170; number(month); glyph(11);
            side_char(18,158,87,0); pair_digits(iso_week(date),173,88); side_char(19,190,87,0);
        }
    } else if(!wide && !color) {
        glyph_y=0;left=6;number(20);glyph((year-30)/10);glyph((year-30)%10);glyph(10);
        number(month);glyph(11);
        left+=4;glyph(13);glyph(14);glyph((date+4)%7?14+(date+4)%7:12);
    }
    for(k=0;k<7;k++) {
        if((k==0 || k==6)!=color) continue;
        x=origin+21*k; y=wide?1:16;
        bar(x,y,4,12); side_char(k,x+4,y,1); bar(x+16,y,5,12);
    }
    for(k=0;k<n;k++) {
        uint8_t col=(first+k)%7;
        uint8_t is_today=k==d;
        x=origin+col*21;
        y=(wide?17:31)+(first+k)/7*(wide?14:12);
        if((is_today || !col || col==6)!=color) continue;
        x+=k<9?7:3;
        if(k>=9) small_digit((k+1)/10,x,y);
        small_digit((k+1)%10,x+(k<9?0:8),y);
        if(is_today){
            x=origin+col*21;
            for(uint8_t i=0;i<20;i++)for(uint8_t j=y-1;j<y+11;j++)
                frame[13u*(x+i)+12-(j>>3)]^=1u<<(j&7);
        }
    }
}
