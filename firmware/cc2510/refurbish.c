// Temporary installer. Only runs with the one-use SRAM request from flash_one.py.
#include <stdint.h>
#include <cc2510fx.h>
#define PRELOAD_IMAGE
#include "preload.h"
static volatile __xdata __at(0xf000) uint8_t request[8];
static volatile __xdata __at(0xf2e0) uint8_t result[32];
static void oscillator(void) {
    SLEEP &= ~4;
    CLKCON=0x80;
    while(!(SLEEP&0x40) || (CLKCON&0x47)) {}
    SLEEP|=4;
    T3CTL=0xf4;
}
static void delay(uint16_t ms) {
    while(ms--) {
        uint8_t a=T3CNT;
        while((uint8_t)(T3CNT-a)<204) {}
    }
}
#define SDA P0_4
#define SCL P0_6
#define NTAG_BUS_ONLY
#define logbuf result
static uint8_t address;
#include "ntag.h"
#include "refurbish_nfc.h"

#define spi flash_spi_byte
static void cmd(uint8_t op){P1_4=0;spi(op);}
static void end(void){P1_4=1;}
static uint8_t status(void){
    uint8_t s;
    cmd(5);s=spi(0);end();return s;
}
static uint8_t ready(void){
    for(uint16_t i=0;i<6000;i++){
        uint8_t s=status();
        if(s==255)return 0;
        if(!(s&1))return 1;
        delay(1);
    }
    return 0;
}
static uint8_t enable(void){
    cmd(6);end();return (status()&0x1f)==2;
}
static uint8_t identified(void){
    cmd(0x9f);
    uint8_t ok=spi(0)==0xef && spi(0)==0x30 && spi(0)==0x11;
    end();return ok;
}
static uint8_t install(void){
    uint16_t i;
    cmd(0xab);end();delay(2);
    if(!identified() || !identified())return 1;
    if(!ready() || !enable())return 2;
    cmd(0xc7);end();
    if(!ready() || !identified())return 3;
    // Read the entire 17-bit array, including the upper 64 KiB.
    cmd(3);spi(0);spi(0);spi(0);
    for(uint8_t block=0;block<32;block++)
        for(i=0;i<4096;i++)if(spi(0)!=255){end();return 4;}
    end();
    if(!identified())return 5;
    for(i=0;i<sizeof(assets);){
        if(!enable())return 6;
        cmd(2);spi(0);spi(0x80+(i>>8));spi(0);
        do{spi(assets[i++]);}while(i<sizeof(assets) && (i&255));
        end();
        if(!ready())return 7;
    }
    cmd(3);spi(0);spi(0x80);spi(0);
    for(i=0;i<sizeof(assets);i++)if(spi(0)!=assets[i]){end();return 8;}
    end();return 0;
}
void main(void){
    EA=0;
    P0=3;P1=0x10;P2=0;
    P0DIR=0x2b;P1DIR=0x75;P2DIR|=7;
    uint8_t nfc_only=request[0]=='N' && request[1]=='F' && request[2]=='C' && request[3]=='!';
    if(nfc_only || (request[0]=='W' && request[1]=='2' && request[2]=='5' && request[3]=='X')){
        request[0]=0;
        result[0]=0;
        for(uint8_t i=4;i<8;i++)result[i]=request[i];
        oscillator();P1_0=1;delay(8);
        result[2]=result[3]=0;
        result[1]=0;
        if(!nfc_only){
            result[1]=install();
            cmd(0xb9);end();
        }
        if(!result[1]){
            DFLOAT();CFLOAT();delay(8);
            result[2]=format_tag();
            DLOW();CLOW();
            if(!result[2])result[3]=0x77;
        }
        P1_0=0;
        result[0]=nfc_only?0xa8:0xa7;
    }
    for(;;){}
}
