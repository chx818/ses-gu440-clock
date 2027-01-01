// One-time board setup, compiled separately. Only the observed 1k layout.
// Keep the factory NDEF contents, UID and I2C address unchanged.
static void prepare(void) {
    uint8_t i;
    TAG=1; P1_4=1; DFLOAT(); CFLOAT(); delay(8);
    if(!discover() || address!=0x55 || !block(0,frame)) goto done;
    if(frame[12]!=0xe1 || (frame[13]!=0x10 && frame[13]!=0x11) ||
       frame[14]!=0x6d) goto done;
    if(!((frame[10]==255 && frame[11]==255 && frame[15]==15) ||
         (!frame[10] && !frame[11] && !frame[15]))) goto done;
    if(!block(0x38,frame+16) || frame[31]<=0xeb) goto done;
    if(frame[24]==255 && frame[25]==63 && frame[26]==127) {
        frame[24]=frame[25]=frame[26]=0;
        if(!write_block(0x38,frame+16)) goto done;
    }
    if(!block(0x38,frame+32)) goto done;
    for(i=0;i<16;i++) if(frame[16+i]!=frame[32+i]) goto done;
    if(frame[24] || frame[25] || frame[26]) goto done;
    frame[0]=address<<1;
    frame[10]=frame[11]=frame[15]=0;
    if(!write_block(0,frame) || !block(0,frame+16)) goto done;
    for(i=1;i<16;i++) if(frame[i]!=frame[16+i]) goto done;
    logbuf[1]=0x77;
done:
    discover();
    TAG=0; P1_4=0; DLOW(); CLOW();
    for(;;) nap();
}
