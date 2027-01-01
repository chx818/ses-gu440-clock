// Single NDEF MIME record, long TLV. All multibyte fields big endian.
#define NOTE_BYTES 700
#define PACKET_BYTES (NOTE_BYTES+12)
#define INPUT_BYTES 800
#ifndef __SDCC
#define __xdata
#define __code
#endif
static const __code char mime[]="application/x-gu440";
static uint16_t crc_byte(uint16_t c,uint8_t v) {
    uint8_t b=8;
    c^=(uint16_t)v<<8;
    while(b--) c=(c&0x8000)? (c<<1)^0x1021 : c<<1;
    return c;
}
static uint16_t crc16(const __xdata uint8_t *p, uint16_t n) {
    uint16_t c=65535;
    while(n--) c=crc_byte(c,*p++);
    return c;
}
static uint16_t word(const __xdata uint8_t *p) {
    return ((uint16_t)p[0]<<8)|p[1];
}
// Returns payload offset, or zero on unsupported/partial writes.
static uint8_t parse(const __xdata uint8_t *p) {
    uint8_t i=0,k;
    uint16_t len;
    while(i<32 && !p[i]) ++i;
    if(p[i++]!=3 || p[i++]!=255) return 0;
    len=word(p+i); i+=2;
    if(len!=6+sizeof(mime)-1+PACKET_BYTES || p[i++]!=0xc2 ||
       p[i++]!=sizeof(mime)-1 || word(p+i) || word(p+i+2)!=PACKET_BYTES) return 0;
    i+=4;
    for(k=0;k<sizeof(mime)-1;k++) if(p[i++]!=mime[k]) return 0;
    if(p[i]!='G'||p[i+2]>=24||p[i+3]>=60||p[i+4]>=60) return 0;
#ifdef CANVAS
#ifdef FIELD_KEEP_POLL
    if(p[i+1]==2) {
        if(p[i+5]>8) return 0;
    } else
#else
    if(p[i+1]==2 || p[i+1]==3) {
        // Bit 7 is the device ACK. Already acknowledged records need no work.
        if(p[i+5]>11) return 0;
    } else
#endif
#endif
    if(p[i+1]!=1||p[i+5]>1) return 0;
    if(crc16(p+i,PACKET_BYTES-2)!=word(p+i+PACKET_BYTES-2)) return 0;
    return i;
}
