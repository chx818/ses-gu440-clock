// Classify the waveform layout, not the printed part number.
#define PANEL_UNKNOWN 0
#define PANEL_JS56 56
#define PANEL_JS80 80
#define PANEL_HEADER 160
static uint8_t panel_kind;
// Reads the OTP copy already captured in frame[0..159] directly (global
// indexing is much cheaper on the 8051 than an __xdata pointer argument).
static uint8_t identify_panel(void){
    if(frame[0]!=0xa5 || frame[1]!=0xa5 || frame[2]!=0xcf || frame[10]!=104)return PANEL_UNKNOWN;
    if(frame[11]==0 && frame[12]==212 && frame[15]==0 && frame[17]==0x88 &&
       frame[48]==frame[128] && frame[56]==frame[136] && frame[64]==frame[144] &&
       frame[56]!=0 && frame[57]==0 && frame[137]!=0)return PANEL_JS80;
    if(frame[11]==212 && frame[15]==0x88 && frame[16]==3 &&
       frame[44]==frame[100] && frame[51]==frame[107] && frame[58]==frame[114] &&
       frame[44]!=0 && frame[44]!=255)return PANEL_JS56;
    return PANEL_UNKNOWN;
}
#ifndef PANEL_TEST
static uint8_t otp_byte(void){
    uint8_t v=0;
    CS=0;
    for(uint8_t i=0;i<8;i++){
        P0_5=1;
#ifdef __SDCC
        NOP();NOP();NOP();NOP();v=(v<<1)|P0_3;P0_5=0;NOP();NOP();
#else
        us(2);v=(v<<1)|(IN(C)&1);P0_5=0;us(2);
#endif
    }
    CS=1;
#ifndef __SDCC
    us(2);
#endif
    return v;
}
static void detect_panel(void){
    uint8_t mismatch=0,i;
    for(uint8_t pass=0;pass<2;pass++){
        CS=1;DC=1;POWER_N=0;delay(10);
        RST=1;delay(5);RST=0;delay(10);RST=1;delay(20);
        cmd(0xa2);
#ifdef __SDCC
        P0DIR&=~8;
#else
        mode(C,0,1);
#endif
        delay(10);otp_byte();
        for(i=0;i<PANEL_HEADER;i++){
            uint8_t v=otp_byte();
            if(!pass)frame[i]=v;
            else mismatch|=frame[i]^v;
        }
        RST=0;delay(5);CS=0;DC=0;POWER_N=1;
#ifdef __SDCC
        P0_3=0;P0DIR|=8;
#else
        output(C,0,0);
#endif
        delay(100);
    }
    panel_kind=mismatch?PANEL_UNKNOWN:identify_panel();
    logbuf[25]=panel_kind;
    logbuf[24]=mismatch;
}
#endif
