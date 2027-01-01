// NT3H2111 block read, open drain with clock stretching.
#ifndef RFRTX023L
#define DLOW() (P0DIR|=0x10)
#define DFLOAT() (P0DIR&=~0x10)
#define CLOW() (P0DIR|=0x40)
#define CFLOAT() (P0DIR&=~0x40)
static void pause_bus(void) {
    volatile uint8_t i=10;
    while(--i) { NOP(); }
}
#else
static void pause_bus(void){us(5);}
#endif
// Strict FD builds yield the I2C bus immediately if the phone's RF field
// returns while a post-field poll is in progress. NXP recommends monitoring FD
// around I2C frames; this prevents a fast Web NFC reconnect from colliding with
// the MCU's packet read / NOR stage / ACK write. Experimental FIELD_KEEP_POLL
// and NO_FD_POLL builds keep their previous behavior.
#if defined(__SDCC) && !defined(RFRTX023L) && !defined(NTAG_BUS_ONLY) && \
    !defined(NO_FD_POLL) && !defined(FIELD_KEEP_POLL) && !defined(CLOCK_TEST)
#define RF_ABORT_ENABLED
static uint8_t rf_guard;
#endif
static uint8_t high_clock(void) {
    uint16_t n=4000;
    CFLOAT();
    while(!SCL && --n) {}
    pause_bus();
    return SCL;
}
static void stop(void) {
    DLOW(); pause_bus(); high_clock(); DFLOAT(); pause_bus();
}
static uint8_t send(uint8_t v) {
    uint8_t i=8,ack;
    do {
        if(v&128) DFLOAT(); else DLOW();
        pause_bus();
        if(!high_clock()) return 0;
        CLOW(); v<<=1;
    } while(--i);
    DFLOAT(); pause_bus();
    if(!high_clock()) return 0;
    ack=!SDA; CLOW();
    return ack;
}
static uint8_t start(uint8_t addr) {
    DFLOAT();
    if(!high_clock() || !SDA) return 0;
    DLOW(); pause_bus(); CLOW();
    return send(addr);
}
#ifdef CLOCK_TEST
#include "build/fixture.h"
#endif
static uint8_t block(uint8_t id,__xdata uint8_t *dst) {
#ifdef CLOCK_TEST
    if(id>=1 && id<=50) {
        for(uint8_t offset=0;offset<16;offset++) dst[offset]=fixture[16*(id-1)+offset];
        return 1;
    }
#endif
#ifdef RF_ABORT_ENABLED
    if(rf_guard && !FD) return 0;
#endif
    uint8_t i,b,v;
    if(!start(address<<1) || !send(id)) goto fail;
    stop();
    for(i=0;i<24;i++) pause_bus();
    if(!start((address<<1)|1)) goto fail;
    for(i=0;i<16;i++) {
        DFLOAT(); b=8; v=0;
        do {
            pause_bus();
            if(!high_clock()) goto fail;
            v=(v<<1)|SDA;
            CLOW();
        } while(--b);
        *dst++=v;
        DLOW(); pause_bus();
        if(!high_clock()) goto fail;
        CLOW();
    }
    stop(); return 1;
fail:
    stop(); return 0;
}

#ifdef FIELD_KEEP_POLL
#ifndef RFRTX023L
// Read NT3H2111 session register NS_REG (block 0xFE, reg 6):
// bit0 RF_FIELD_PRESENT, bit1 EEPROM_WR_BUSY, bit5 RF_LOCKED.
// Powers the NFC rail itself; returns 0 on NACK (treated as "not safe").
static uint8_t rfb,rfv;
static uint8_t rf_ns(void) {
    TAG=1; P1_4=1; DFLOAT(); CFLOAT(); delay(4);
    rfv=0;
    if(!start(address<<1) || !send(0xfe) || !send(6)) goto out;
    stop();
    rfb=24; do { pause_bus(); } while(--rfb);
    if(!start((address<<1)|1)) goto out;
    DFLOAT(); rfb=8;
    do {
        pause_bus();
        if(!high_clock()) goto out;
        rfv=(rfv<<1)|SDA;
        CLOW();
    } while(--rfb);
    DLOW(); pause_bus();
    if(!high_clock()) goto out;
    CLOW();
out:
    stop(); TAG=0; DLOW(); CLOW();
    return rfv;
}
#endif
#endif
static uint8_t seen_packet;
#ifndef RFRTX023L
static uint8_t flash_spi_byte(uint8_t v) {
    uint8_t i,r=0;
    for(i=0;i<8;i++) { P1_6=(v&128)!=0; P1_5=1; r=(r<<1)|P1_7; P1_5=0; v<<=1; }
    return r;
}
static void probe_flash(void) {
    uint8_t a,b,c;
    P1_4=1; P1_5=0; P1_6=0; P1DIR|=0x70; P1DIR&=~0x80;
    P1_4=0; flash_spi_byte(0xab); P1_4=1; delay(1);
    P1_4=0; flash_spi_byte(0x9f); a=flash_spi_byte(0); b=flash_spi_byte(0); c=flash_spi_byte(0); P1_4=1;
    P1_4=0; flash_spi_byte(0xb9); P1_4=1; delay(1);
    logbuf[27]=a; logbuf[28]=b; logbuf[29]=c;
}

#endif
static uint8_t write_block(uint8_t id,const __xdata uint8_t *src) {
    uint8_t i,ok=0;
#ifdef RF_ABORT_ENABLED
    if(rf_guard && !FD) return 0;
#endif
    if(!start(address<<1) || !send(id)) goto end;
    for(i=0;i<16;i++) if(!send(src[i])) goto end;
    ok=1;
end:
    stop(); delay(10); return ok;
}
#ifndef NTAG_BUS_ONLY
static uint8_t discover(void) {
    uint8_t i;
    address=0x55;
#ifdef RFRTX023L
    for(i=0;i<1;i++) {
#else
    for(i=0;i<121;i++) {
#endif
#ifdef RF_ABORT_ENABLED
        if(rf_guard && !FD) break;
#endif
        if(i) address=i;
        if(!SCL || !SDA) break;
        if(start(address<<1)) {
            stop();
            if(block(0,frame) && frame[0]==4) {
                logbuf[7]=address;
                for(i=0;i<4;i++) logbuf[16+i]=frame[12+i];
                logbuf[24]=frame[10]; logbuf[25]=frame[11];
#ifdef PREPARE_GU440
                if(block(0x38,frame)) {
                    logbuf[26]=frame[8]; logbuf[27]=frame[9]; logbuf[28]=frame[10];
                    logbuf[29]=frame[15];
                }
#endif
                return 1;
            }
        }
        stop();
    }
    address=0; return 0;
}
// Reserve user block 0x36 outside our NDEF TLV for the last accepted
// timestamp and signed rate. Restore rate, never reconstruct wall time.
static void load_rate(void) {
    uint8_t i;
    if(!block(0x36,frame) || frame[0]!=0x47 || frame[1]!=0x55 ||
       word(frame+14)!=crc16(frame,14)) return;
    for(i=0;i<6;i++) token[i]=frame[i];
    rate=(int16_t)word(frame+6);
    if(rate>11093 || rate< -11093) rate=0;
    apply_rate();
}
static void save_rate(void) {
    uint8_t i;
    uint16_t c;
    for(i=0;i<6;i++) frame[i]=token[i];
    frame[6]=rate>>8; frame[7]=rate;
    for(i=8;i<14;i++) frame[i]=0;
    c=crc16(frame,14);
    frame[14]=c>>8; frame[15]=c;
    if(!write_block(0x36,frame) || !block(0x36,frame+16)) ++logbuf[10];
    else for(i=0;i<16;i++) if(frame[i]!=frame[16+i]) { ++logbuf[10]; break; }
}
#ifdef CANVAS
#include "canvas.h"
static uint8_t acknowledge(uint8_t pos) {
    uint8_t i;
    // Only update one block, and only if it still contains this transaction.
    if(pos!=29 || !block(3,frame+800)) return 0;
    for(i=0;i<16;i++) if(frame[800+i]!=frame[32+i]) return 0;
    frame[802]|=128;
    return write_block(3,frame+800);
}
#endif
static uint8_t last_poll;
static uint8_t poll_tag(uint8_t boot) {
    uint8_t i,pos,same,ok=1;
    uint16_t j;
#ifdef RF_ABORT_ENABLED
    rf_guard=!boot;
#endif
    TAG=1;
#ifndef RFRTX023L
    P1_4=1;
#endif
    DFLOAT(); CFLOAT();
    delay(4);
#ifndef CANVAS
    logbuf[8]=P0; logbuf[9]=P1;
#endif
#ifdef CANVAS
    if(boot) init_canvas();
#endif
    if(!address && !discover()) { ok=0; goto done; }
    if(boot) load_rate();
    if(!block(1,frame)) { ++logbuf[10]; ok=0; goto done; }
    logbuf[11]=frame[0];
#ifdef CANVAS
    logbuf[12]=slot>>8;
#else
    logbuf[12]=frame[1];
#endif
    if(frame[0]!=3 && frame[0]!=0) goto done;
    if(frame[0]==3 && frame[1]!=255) goto done;
#ifdef CANVAS
    if(frame[0]==3 && frame[4]==0xc2) {
        if(!block(2,frame+16) || !block(3,frame+32)) { ok=0; goto done; }
        if(frame[29]=='G' && frame[30]==2 && (frame[34]&128)) goto done;
    }
    if(frame[30]!=2 && seen_packet && frame[0]==3 && frame[4]==0xc2) {
#else
    if(seen_packet && frame[0]==3 && frame[4]==0xc2) {
#endif
        if(!block(3,frame+32)) { ok=0; goto done; }
        for(i=0;i<4 && token[2+i]==frame[35+i];i++) {}
        if(i==4) goto done;
    }
    for(i=1;i<INPUT_BYTES/16;i++) {
        if(!block(1+i,frame+16*i)) { ++logbuf[10]; ok=0; goto done; }
    }
    pos=parse(frame);
    if(!pos) { ++logbuf[20]; ok=0; goto done; }
    same=token[0]==0x47 && token[1]==0x55;
    for(i=0;i<4;i++) if(token[2+i]!=frame[pos+6+i]) same=0;
#ifdef CANVAS
    #ifdef FIELD_KEEP_POLL
    if(frame[pos+1]==2) {
#else
    if(frame[pos+1]>=2) {
#endif
        uint8_t result;
        if(pos!=29 || boot || !storage_ok) goto done;
        if(!nor_open()) { nor_sleep(); ok=0; goto done; }
        result=stage_part(frame[pos+5],frame+pos+10);
        nor_sleep();
        if(!result || !acknowledge(pos)) { ok=0; goto done; }
        if(result==1) goto done;
        seen_packet=0; dirty=1;
    } else
#endif
    if(!same || !seen_packet) {
#ifdef CANVAS
        custom=0;
#endif
        seen_packet=1;
        for(j=0;j<NOTE_BYTES;j++) note[j]=frame[pos+10+j];
        red=frame[pos+5]; dirty=1;
        if(boot) {
            token[0]=0x47; token[1]=0x55;
            for(i=0;i<4;i++) token[i+2]=frame[pos+6+i];
        }
    }
    if(!same && !boot) {
        uint32_t stamp=((uint32_t)word(frame+pos+6)<<16)|word(frame+pos+8);
        int32_t delta=(int32_t)frame[pos+2]*3600L+frame[pos+3]*60u+frame[pos+4]-(int32_t)(stamp%86400UL);
        uint16_t local_day=stamp/86400UL;
        if(delta>50400L) --local_day;
        if(delta< -43200L) ++local_day;
        calibrate(stamp);
#ifdef RFRTX023L
        __asm volatile("cpsid i":::"memory");
#endif
        set_time(frame[pos+2],frame[pos+3],frame[pos+4]);
#ifdef RFRTX023L
        today=local_day;
        __asm volatile("cpsie i":::"memory");
#else
        EA=0; today=local_day; EA=1;
#endif
        token[0]=0x47; token[1]=0x55;
        for(i=0;i<4;i++) token[2+i]=frame[pos+6+i];
        ++logbuf[21];
#ifndef CLOCK_TEST
        save_rate();
#endif
    }
done:
#ifdef RF_ABORT_ENABLED
    rf_guard=0;
#endif
#if !defined(PREPARE_GU440) && !defined(CLOCK_TEST) && !defined(CANVAS)
    if(boot) probe_flash();
#endif
#ifndef RFRTX023L
    P1_4=1;
#endif
    TAG=0;
    DLOW(); CLOW();
    return ok;
}

static void service(void) {
#ifdef RFRTX023L
    __asm volatile("cpsid i":::"memory");
#else
    EA=0;
#endif
    logbuf[3]=hh; logbuf[4]=mm; logbuf[5]=ss;
#ifdef RFRTX023L
    __asm volatile("cpsie i":::"memory");
#else
    EA=1;
#endif
    logbuf[6]=valid;
#ifdef RFRTX023L
    if((uint8_t)(uptime-last_poll)>=2) {
        last_poll=uptime;
        poll_tag(0);
    }
#elif defined(NO_FD_POLL)
    if((uint8_t)(uptime-last_poll)>=2) {
        last_poll=uptime;
        poll_tag(0);
    }
#else
    // NTAG FD (P1_1) is low while an NFC field is present. Never touch the
    // tag over I2C while a phone owns the field: NT3H2111 arbitration would
    // NAK the phone's NDEF read/write. Poll right after the field is gone and
    // otherwise keep the bus idle (60 s fallback poll in case FD is unused).
    {
        uint8_t fw=field_wake;
        field_wake=0;
        if(FD) {
            uint8_t age=(uint8_t)(uptime-last_poll);
            if(!(fw||age>=(poll_fails?1:60))) return;
        } else {
#ifdef FIELD_KEEP_POLL
            // Experimental auto-continue while the phone stays in the field:
            // only poll when NS_REG says field present and RF side idle.
            uint8_t ns=rf_ns();
            if(!((ns&1) && !(ns&0x22))) return;
#else
            return;
#endif
        }
    }
    last_poll=uptime;
    poll_fails=poll_tag(0)?0:(uint8_t)(poll_fails+1);
    if(poll_fails>6) poll_fails=0;
#endif
}
#endif // NTAG_BUS_ONLY
