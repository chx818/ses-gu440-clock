// 213 JS0E1. Each group contains repeat count and six level/duration pairs.
static void js_wave(uint8_t r,uint8_t reverse){
    uint8_t level=r==0x22?128:r==0x23?64:0;
    if(reverse && level)level^=192;
    cmd(r);CS=0;
#if defined(JS0C1_WAVE) || defined(PANEL_AUTO)
#ifdef PANEL_AUTO
    if(panel_kind==PANEL_JS80){
#endif
    // SE2213JS0C1 OTP: 80-byte stride, 8-byte groups (repeat, levels, 6 durations).
#ifdef JS_CLEAN
    uint8_t other=level?level^192:0;
    for(uint8_t t=2;t<=4;t+=2){
        shift(1);shift(other|(level>>2)|(other>>4)|(level>>6));
        shift(t);shift(t);shift(t);shift(t);shift(1);shift(1);
    }
    shift(1);shift(level);shift(50);
    uint8_t start=24;
#else
    shift(1);shift(level);shift(32);
    uint8_t start=8;
#endif
    for(uint8_t j=0;j<5;j++)shift(1);
    for(uint8_t j=start;j<80;j++)shift(0);
#ifdef PANEL_AUTO
    }else{
#endif
#endif
#ifndef JS0C1_WAVE
#ifdef JS_CLEAN
    uint8_t opposite=level?level^192:0;
    for(uint8_t d=2;d<=4;d+=2){
        shift(1);
        shift(opposite|d);shift(level|d);
        shift(opposite|d);shift(level|d);
        shift(1);shift(1);
    }
    shift(1);shift(level|18);shift(level|16);shift(level|16);
#else
    shift(1);shift(level|12);shift(level|12);shift(level|12);
#endif
    shift(1);shift(1);shift(1);
#ifdef JS_CLEAN
    uint8_t start=21;
#else
    uint8_t start=7;
#endif
    for(uint8_t i=start;i<56;i++)shift(i%7==0?1:0);
#endif
#ifdef PANEL_AUTO
    }
#endif
    CS=1;
}
static void js_plane(uint8_t bank,uint8_t minute){
    clear_plane();moving=1;
    digit(74,minute/10);digit(102,minute%10);
    moving=0;
    transmit(bank);
}
static int js_refresh(uint8_t minute){
    int ok=0;
    sample_temperature();
    if(temperature<0 || temperature>40)return 0;
    logbuf[13]=logbuf[15]=logbuf[31]=0;
    logbuf[19]=1;
    CS=1;DC=1;POWER_N=0;delay(10);
    RST=1;delay(5);RST=0;delay(10);RST=1;delay(20);
    cmd(0);spi(0x0e);
    if(!wait_ready(8))goto off;
    cmd(0xe5);spi(temperature);
    cmd(0xe0);spi(2);
    cmd(0);CS=0;shift(0xff);shift(0x8f);CS=1;
    cmd(0x50);spi(7);
    delay(160);
    for(uint8_t r=0x20;r<=0x24;r++)js_wave(r,0);
    js_plane(0x10,shown);
    js_plane(0x13,minute);
    cmd(4);spi(0);
    if(!wait_ready(1))goto off;
    cmd(0x12);spi(0);
    for(uint8_t n=0;BUSY && n<100;n++)delay(1);
#ifdef __SDCC
    unsigned ms=0;
    while(!BUSY && ms<4000){delay(1);++ms;}
#else
    uint32_t t=cycles;
    while(!BUSY && cycles-t<19000u*4000)delay(1);
    unsigned ms=(cycles-t)/19000;
#endif
    logbuf[16]=ms>>8;logbuf[17]=ms;
    if(ms)logbuf[13]|=2;
    if(!BUSY && !wait_ready(2))goto off;
    delay(100);cmd(2);
    if(!wait_ready(4))goto off;
    if(ms>=100 && ms<4000){
        logbuf[19]=0;logbuf[31]|=2;
        ++logbuf[14];++logbuf[18];ok=1;
    }
off:
    RST=0;delay(10);CS=0;DC=0;P0_3=0;POWER_N=1;
    return ok;
}
