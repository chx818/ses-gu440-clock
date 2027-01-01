#include "render.h"
static void shift(uint8_t v){
    for(uint8_t b=0;b<8;b++){
#ifdef __SDCC
        P0_3=(v&128)!=0;P0_5=1;v<<=1;P0_5=0;
#else
        P0_3=v>>7;P0_5=1;v<<=1;P0_5=0;
#endif
    }
}
static void spi(uint8_t v){CS=0;shift(v);CS=1;}
static void cmd(uint8_t v){DC=0;spi(v);DC=1;}
static void transmit(uint8_t c){
    cmd(c);CS=0;
    for(unsigned i=0;i<sizeof frame;i++)shift(frame[i]);
    CS=1;
}
static int wait_ready(unsigned stage){
    uint8_t start=uptime;
    delay(5);
    while(!BUSY){
        logbuf[13]|=stage;
        unsigned dt=(uint8_t)(uptime-start);
        if(dt>=(stage==2?90:5)){
            logbuf[15]=stage;return 0;
        }
        if(stage==2){
            nap();service();
        }else delay(1);
    }
    if(stage==2)logbuf[2]=uptime-start;
    logbuf[31]|=stage;
    delay(10);
    return 1;
}
// PDI small COG global update, 2.13" 212 x 104.
static void refresh(void){
    logbuf[13]=logbuf[15]=logbuf[31]=0;
    CS=1;DC=1;POWER_N=0;delay(10);
    RST=1;delay(5);RST=0;delay(10);RST=1;delay(10);
    cmd(0);spi(0x0e);
    if(!wait_ready(8))goto off;
    cmd(0xe5);spi(temperature<0?0:temperature>40?40:temperature);
    cmd(0xe0);spi(2);
    cmd(0);CS=0;shift(0xcf);shift(0x8d);CS=1;
    transmit(0x10);
    render_red();
    if(canvas_error){logbuf[15]=16;goto off;}
    transmit(0x13);
    cmd(4);spi(0);
    if(!wait_ready(1))goto off;
    cmd(0x12);spi(0);
    if(!wait_ready(2))goto off;
    cmd(2);
    if(!wait_ready(4))goto off;
    ++logbuf[14];
off:
    RST=0;CS=0;DC=0;P0_3=0;POWER_N=1;
}
