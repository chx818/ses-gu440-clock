// Two 8 KiB slots, physical sectors 4..7 only. Slot-relative addressing.
#define SLOT_A 0x4000u
#define SLOT_B 0x6000u
#define PART 690u
#define DATA_START 256u
// Festival resource blob injected in the final canvas chunk's padding.
#define CONFIG_OFF 0x1700u
#define FEST_REC 50u
#define FEST_BYTES 499u
#ifdef __SDCC
// PM2 keeps XDATA 0xF000-0xFDA1 only (0xFDA2-0xFEFF is lost). active and
// geom must survive sleep; work/check are scratch and go to the linker XSEG.
static __xdata __at(0xF2C0) uint8_t active[16];
#else
static __xdata uint8_t active[16];
#endif
static __xdata uint8_t work[16], check[16];
static uint16_t slot;
static uint8_t custom, storage_ok;
#ifdef RFRTX023L
#include "storage.h"
#elif !defined(MOCK_NOR)
static void nor_cmd(uint8_t op) { P1_4=0; flash_spi_byte(op); }
static void nor_end(void) { P1_4=1; }
static void nor_address(uint8_t op,uint16_t a) {
    nor_cmd(op); flash_spi_byte(0); flash_spi_byte(a>>8); flash_spi_byte(a);
}
static uint8_t nor_open(void) {
    uint8_t ok;
    nor_cmd(0xab); nor_end(); delay(2);
    nor_cmd(0x9f);
    ok=flash_spi_byte(0)==0xef && flash_spi_byte(0)==0x30 && flash_spi_byte(0)==0x11;
    nor_end(); return ok;
}
static void nor_sleep(void) { nor_cmd(0xb9); nor_end(); }
static void nor_begin(uint16_t a) { nor_address(3,a); }
static uint8_t nor_get(void) { return flash_spi_byte(0); }
static uint8_t nor_wait(void) {
    uint16_t left=1200;
    do {
        uint8_t s;
        nor_cmd(5); s=nor_get(); nor_end();
        if(!(s&1)) return 1;
        delay(1);
    } while(--left);
    return 0;
}
static uint8_t nor_write(uint16_t a,const __xdata uint8_t *src,uint16_t n) {
    if(a<SLOT_A || a>=0x8000u || n>0x8000u-a) return 0;
    while(n) {
        uint16_t i,k=256u-(a&255);
        if(k>n) k=n;
        nor_cmd(6); nor_end(); nor_address(2,a);
        for(i=0;i<k;i++) flash_spi_byte(src[i]);
        nor_end();
        if(!nor_wait()) return 0;
        nor_begin(a);
        for(i=0;i<k;i++) if(nor_get()!=src[i]) { nor_end(); return 0; }
        nor_end(); a+=k; src+=k; n-=k;
    }
    return 1;
}
static uint8_t nor_blank(uint16_t a) {
    uint16_t i;
    nor_begin(a);
    for(i=0;i<4096;i++) if(nor_get()!=255) { nor_end(); return 0; }
    nor_end(); return 1;
}
static uint8_t nor_reset(uint16_t a) {
    uint8_t i,owned;
    if((a!=SLOT_A && a!=SLOT_B) || a==slot) return 0;
    nor_begin(a);
    owned=nor_get()=='G' && nor_get()=='C' && nor_get()==2;
    nor_end();
    if(!owned) return nor_blank(a) && nor_blank(a+4096);
    // Erase payload sector first so ownership survives a power interruption.
    for(i=0;i<2;i++) {
        uint16_t b=i?a:a+4096;
        if(nor_blank(b)) continue;
        nor_cmd(6); nor_end(); nor_address(0x20,b); nor_end();
        if(!nor_wait() || !nor_blank(b)) return 0;
    }
    return 1;
}
#endif
static void read_header(uint16_t a) {
    uint8_t i;
    nor_begin(a);
    for(i=0;i<16;i++) work[i]=nor_get();
    nor_end();
}
static uint8_t marked(uint16_t a) {
    uint8_t v;
    nor_begin(a); v=nor_get(); nor_end(); return v==0x5a;
}
static uint8_t mark(uint16_t a) {
    check[0]=0x5a; return nor_write(a,check,1);
}
// Header: GC 02 sequence, CRC16 of lengths+layout+stream, lengths,
// x, y, date y (255=off), flags, header CRC. Each plane raw or PackBits.
#include "sky_data.h"
#ifndef RFRTX023L
#include "preload.h"
#define SKY_CACHE 0x8000u
#endif
// Free layout: physical anchor and transform in header, date anchor/transform
// and inclusive minute bounds after the red plane. 5512 + 7 fits 8 packets.
#ifdef __SDCC
static __xdata __at(0xF2D0) uint8_t geom[7];
#else
static __xdata uint8_t geom[7];
#endif
static uint8_t free_layout(void){return custom && (active[13]&0xe0)==0xa0;}
static uint8_t layout_ok(const __xdata uint8_t *p) {
    if((p[7]&0xf8)==0xa0)return word(p)>0 && word(p)<=2756 &&
        word(p+2)>7 && word(p+2)<=2763 && p[4]<212 && p[5]<104 &&
        (p[6]&63)>=4 && (p[6]&63)<=14;
    if(p[7]==128) return word(p)>0 && word(p)<=2756 && word(p+2)>0 && word(p+2)<=2756;
    if(p[7]&64) return (p[7]==89 || p[7]==121 || p[7]==73 || p[7]==105) &&
        (word(p)==SKY_BYTES
#ifndef RFRTX023L
         || word(p)==2
#endif
        ) && word(p+2)==1 && p[4]==7 && p[5]==16 && p[6]==0;
    return word(p)>0 && word(p)<=2756 && word(p+2)>0 && word(p+2)<=2756 &&
        p[4]<=93 && p[5]<=64 && !(p[5]&7) &&
        (p[6]==255 || (p[6]<=89 && (p[6]+15<=p[5] || p[6]>=p[5]+40))) && p[7]<64 && (!(p[7]&24) || (p[6]==0 && (p[7]&24)!=24));
}
static uint8_t decode(uint16_t a,uint16_t n,uint8_t draw) {
    uint16_t out=0;
    uint8_t k,v,run;
    nor_begin(a);
    if(n==2756) {
        if(draw) while(out<2756) frame[out++]=nor_get();
        nor_end(); return 1;
    }
    while(n) {
        v=nor_get(); --n; run=v&128; k=(v&127)+1;
        if(out+k>2756 || n<(run?1:k)) { nor_end(); return 0; }
        if(run) { v=nor_get(); --n; }
        do {
            if(!run) { v=nor_get(); --n; }
            if(draw) frame[out]=v;
            ++out;
        } while(--k);
    }
    nor_end();
    return out==2756 && !n;
}
static uint8_t valid_slot(uint16_t a) {
    uint16_t c,n,b,r;
    if(work[0]!='G'||work[1]!='C'||work[2]!=2||crc16(work,14)!=word(work+14)||
        !layout_ok(work+6)) return 0;
    b=word(work+6); r=word(work+8); n=b+r;
#ifndef RFRTX023L
    if((work[13]&64) && b==2){
        c=65535;
        nor_begin(SKY_CACHE);
        for(uint16_t i=0;i<SKY_BYTES;i++)c=crc_byte(c,nor_get());
        nor_end();
        if(c!=SKY_CRC)return 0;
        nor_begin(a+DATA_START);
        uint16_t tag=(uint16_t)nor_get()<<8;
        tag|=nor_get();nor_end();
        if(tag!=SKY_CRC)return 0;
    }
#endif
    c=crc16(work+6,8);
    nor_begin(a+DATA_START);
    while(n--) c=crc_byte(c,nor_get());
    nor_end();
    if((work[13]&0xe0)==0xa0)r-=7;
    return c==word(work+4) && ((work[13]&64) || (decode(a+DATA_START,b,0) && decode(a+DATA_START+b,r,0)));
}
static void activate(uint16_t a) {
    uint8_t i;
    for(i=0;i<16;i++) active[i]=work[i];
    slot=a; custom=1;
    if(free_layout()){
        nor_begin(a+DATA_START+word(active+6)+word(active+8)-7);
        for(i=0;i<7;i++)geom[i]=nor_get();
        nor_end();
    }
}
static void mount_canvas(void) {
    uint16_t a;
    slot=0; custom=0;
    storage_ok=nor_open();
    if(storage_ok) for(a=SLOT_A;a<=SLOT_B;a+=8192) {
        read_header(a);
        if(marked(a+32) && (!slot || (uint8_t)(work[3]-active[3])<128) && valid_slot(a))
            activate(a);
    }
    nor_sleep();
}
static uint8_t matches(const __xdata uint8_t *h,const __xdata uint8_t *p) {
    uint8_t i;
    for(i=0;i<10;i++) if(h[i+4]!=p[i]) return 0;
    return 1;
}
// The final almanac chunk carries the festival blob in body bytes 201..699.
static uint8_t save_fest(uint16_t a) {
    if(frame[240]!='F') return 1;
    return nor_write(a+CONFIG_OFF,frame+240,FEST_BYTES);
}
#ifndef FIELD_KEEP_POLL
#ifdef RFRTX023L
static uint8_t save_resource(void) { return 0; }
#else
static uint8_t save_resource(void) {
    uint16_t off=CONFIG_OFF;
    if(frame[39]!='R'||!slot||frame[40]>=frame[41]||frame[41]>3)return 0;
    if(frame[40]==1)off+=696u;else if(frame[40]==2)off+=1392u;
    else {
        nor_cmd(6); nor_end(); nor_address(0x20,slot+0x1000u); nor_end();
        if(!nor_wait())return 0;
    }
    uint8_t ok=nor_write(slot+off,frame+43,696u);
    // Re-render only after the whole resource blob is present, so intermediate
    // taps stay responsive and cannot start a refresh with a partial table.
    if(ok && frame[40]+1==frame[41]) dirty=1;
    return ok;
}
#endif
#endif
// 0 reject, 1 staged, 2 committed. Retrying a staged part is idempotent;
// a committed packet is skipped by its ACK bit (restart at part 0 if ACK was lost).
static uint8_t stage_part(uint8_t part,const __xdata uint8_t *p) {
#ifndef FIELD_KEEP_POLL
    if(p[0]=='R') return save_resource();
#endif
    uint16_t a=slot==SLOT_A?SLOT_B:SLOT_A,n,off,c,i;
    if(part==8) { custom=slot!=0; return 2; }
    if(part>7 || !layout_ok(p+2)) return 0;
    n=word(p+2)+word(p+4); off=part*PART;
    if(off>=n) return 0;
    read_header(a);
    if(!part && (!matches(work,p) || marked(a+32) || crc16(work,14)!=word(work+14))) {
        if(!nor_reset(a)) return 0;
        work[0]='G'; work[1]='C'; work[2]=2; work[3]=slot?active[3]+1:1;
        for(i=0;i<10;i++) work[i+4]=p[i];
        c=crc16(work,14); work[14]=c>>8; work[15]=c;
        if(!nor_write(a,work,16)) return 0;
    }
    if(!matches(work,p) || marked(a+32) || crc16(work,14)!=word(work+14)) return 0;
    for(i=0;i<part;i++) if(!marked(a+16+i)) return 0;
    if(!marked(a+16+part)) {
        if(!nor_write(a+DATA_START+off,p+10,(uint16_t)(n-off)>PART?PART:(uint16_t)(n-off)) || !mark(a+16+part)) return 0;
    }
    if(off+PART<n) return 1;
    if(!valid_slot(a) || !mark(a+32)) return 0;
    if(!save_fest(a)) return 0;
    activate(a); return 2;
}
static uint8_t canvas_plane(uint8_t color) {
    uint16_t b=word(active+6);
    uint8_t ok;
    TAG=1; delay(4);
    ok=nor_open() && decode(slot+DATA_START+(color?b:0),color?word(active+8)-(free_layout()?7:0):b,1);
    nor_sleep(); TAG=0;
    return ok;
}

#ifndef MOCK_NOR
#if !defined(RFRTX023L)
// The five-line ROM renderer already provides the default when no slot exists.
static void init_canvas(void){
    probe_flash();
    mount_canvas();
    logbuf[12]=slot>>8;
}
#else
#include "factory.h"
// GF requests a one-shot restore via the host date mailbox. Normal GD sync preserves the active layout.
static void init_canvas(void) {
    uint8_t k;
    uint16_t j;
#ifndef RFRTX023L
    probe_flash();
#endif
    mount_canvas();
    if(storage_ok && (!slot || restore_face) && nor_open()) {
        if((restore_face && slot) || (nor_blank(SLOT_A) && nor_blank(SLOT_A+4096) &&
           nor_blank(SLOT_B) && nor_blank(SLOT_B+4096))) {
            for(k=0;k<sizeof(factory)/700;k++) {
                for(j=0;j<700;j++) frame[j]=factory[k][j];
                if(!stage_part(k,frame)) break;
            }
        }
        nor_sleep();
        mount_canvas();
    }
    logbuf[12]=slot>>8;
}
#endif
#endif
