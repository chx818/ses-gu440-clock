// Days since 1970. Solar boundaries use the civil day of the gateway's UTC+8 terms.
static uint8_t sky_hour;
static uint8_t packed2(uint16_t a,uint16_t i){
    sky_seek(a+(i>>2));
    uint8_t b=nor_get();nor_end();
    return (b>>(2*(i&3)))&3;
}
static uint16_t term_day(uint8_t y,uint8_t t){
    return termBase[t]+packed2(0,24u*y+t);
}
static void pillar(uint8_t x,uint8_t label,uint8_t stem,uint8_t branch,uint8_t red_plane){
    if(red_plane){
        bar(x,86,1,12);side_char(label,x+1,86,1);bar(x+13,86,1,12);
    }else{
        side_char(23+stem%10,x+17,86,0);
        side_char(33+branch%12,x+29,86,0);
    }
}
static void moon_text(uint8_t v,uint8_t compact){
    uint8_t pct=light[v>60?120-v:v],i,k;
    uint8_t phase=v<5||v>=116?0:v<26?1:v<35?2:v<56?3:v<65?4:v<86?5:v<95?6:7;
    uint8_t x=compact?181:171;
    if(!compact){
        bar(137,18,22,12);side_char(15,159,18,1);side_char(112,171,18,1);bar(183,18,23,12);
        side_char(18,148,66,0);pair_digits(iso_week(today),163,67);side_char(19,180,66,0);
    }
    k=phase==0||phase==4||phase==7?2:3;
    for(i=0;i<k;i++)side_char(moonChars[3*phase+i],x-6*k+12*i,34,0);
    if(pct==100)small_digit(1,x-18,50);
    else x-=4;
    pair_digits(pct%100,x-10,50);
    bar(x+7,50,3,3);bar(x+13,57,3,3);
    for(i=0;i<8;i++)dot(x+15-i,51+i);
}
static uint8_t fest_flags;
static uint16_t fest_addr;
static uint8_t fm_i,fm_count,fm_a,fm_b;
static uint16_t fm_addr;
static uint8_t fest_match(void){
    nor_begin(slot+CONFIG_OFF);
    if(nor_get()!='F'||nor_get()!='C'){nor_end();return 0;}
    fest_flags=nor_get();fm_count=nor_get();nor_end();
    fm_addr=slot+CONFIG_OFF+4;
    for(fm_i=0;fm_i<fm_count;fm_i++,fm_addr+=FEST_REC){
        nor_begin(fm_addr);fm_a=nor_get();fm_b=nor_get();nor_end();
        if((!(fm_a&0x80)?(fm_a==cal_month && fm_b==cal_dom):
            ((fm_a&0x7f)==cal_month && cal_dom>=(fm_b&31) && cal_dom<(fm_b&31)+7 && cal_wday==(fm_b>>5)))){
            fest_addr=fm_addr+2;return 2;
        }
    }
    return 1;
}
static uint16_t al_day,al_d,al_n,al_idx;
static uint8_t al_y,al_t,al_yr,al_mo,al_dy,al_h,al_delta,al_compact,al_cycle,al_fm,al_current;
static int16_t al_age,al_span;
static void almanac(uint8_t plane){
    al_day=today;
    if(!valid||al_day<10957u||al_day>47481u)return;
    al_d=al_day-10957u;al_y=0;al_t=0;
    while(al_d>=(al_n=365u+(!(al_y&3)))){al_d-=al_n;++al_y;}
    while(al_t<24 && term_day(al_y,al_t)<=al_d)++al_t;
    al_compact=month_mode()==8;
    if(al_compact){month_grid(plane);if(!plane)bar(148,0,1,104);}
    if(!plane){
        al_cycle=lunar_cycle(al_day,al_compact?1:2);
        if(!al_compact){glyph_y=0;calendar(al_day);}
        al_fm=fest_match();
        if(al_fm){
            if(!(fest_flags&1))festival=255;
            if(al_fm==2 && festival==255)festival=0x80;
        }
        if(al_compact){glyph_y=17;left=158;number(20);glyph(al_y/10);glyph(al_y%10);glyph(10);}
        al_idx=moon_index;
        al_age=24*(int16_t)(moon_day-1)+sky_hour-6*packed2(MOON_OFF,al_idx)-3;
        al_span=24*(29+(lunations[al_idx]>>5))+6*((int16_t)packed2(MOON_OFF,al_idx+1)-packed2(MOON_OFF,al_idx));
        if(al_age<0)al_age+=al_span;
        if(!al_compact || !(active[13]&32))moon_text((uint8_t)(((uint32_t)al_age*120+al_span/2)/al_span),al_compact);
        if(!al_compact && festival==255){
        side_char(23+al_cycle%10,76,66,0);side_char(33+al_cycle%12,88,66,0);
        side_char(45+al_cycle%12,100,66,0);side_char(20,112,66,0);
        }
    }else{
        bar(al_compact?152:6,81,al_compact?58:200,1);
        if(festival!=255){
            uint8_t x=al_compact?169:88,b=al_compact?86:66;
            if(festival&0x80){side_addr=fest_addr;side_char(128,x,b,1);side_addr+=24;side_char(128,x+12,b,1);}
            else {side_char(festChars[festival],x,b,1);side_char(festChars[festival+1],x+12,b,1);}
        }
    }
    if(al_compact && !(active[13]&32)){
        if(plane && festival==255){
            side_char(18,158,87,0);pair_digits(iso_week(al_day),173,88);side_char(19,190,87,0);
        }
        return;
    }
    if(active[13]&32){
        al_current=al_t && term_day(al_y,al_t-1)==al_d;
        if(al_current)--al_t;
        al_delta=al_t==24?al_n-al_d+term_day(al_y+1,0):term_day(al_y,al_t)-al_d;
        if(al_t==24)al_t=0;
        if(al_compact){
            if(plane){
                side_char(termChars[2*al_t],169,35,0);side_char(termChars[2*al_t+1],181,35,0);
                if(festival==255){side_char(18,158,87,0);pair_digits(iso_week(al_day),173,88);side_char(19,190,87,0);}
            }else{
                if(al_current){side_char(60,169,50,0);side_char(0,181,50,0);}
                else{side_char(58,158,50,0);pair_digits(al_delta,174,51);side_char(59,192,50,0);}
            }
        }else if(plane){
            side_char(termChars[2*al_t],al_current?35:21,86,0);side_char(termChars[2*al_t+1],al_current?47:33,86,0);
            bar(89,90,116u*(al_d+1)/al_n,5);
        }else{
            side_char(al_current?60:58,6,86,0);
            if(al_current)side_char(0,18,86,0);
            else{pair_digits(al_delta,49,87);side_char(59,66,86,0);}
            bar(89,87,116,1);bar(89,97,116,1);
        }
    }else{
        al_yr=(al_y+16-(al_t<3))%60;
        al_mo=((al_t+1)/2+10)%12;
        al_dy=(al_day+17u)%60;al_h=((sky_hour+1)/2)%12;
        pillar(6,20,al_yr,al_yr,plane);
        pillar(59,15,al_yr%5*2+2+al_mo,al_mo+2,plane);
        pillar(112,0,al_dy,al_dy,plane);
        pillar(165,57,al_dy%5*2+al_h,al_h,plane);
    }
}
