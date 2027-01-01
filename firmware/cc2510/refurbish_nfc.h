// ERASE only. Keep the regular clock and in-place upgrades non-destructive.
static __xdata uint8_t head[16],tail[16],check_buf[16],empty_data[16];
static uint8_t commit_tag(uint8_t id, const __xdata uint8_t *wanted){
    uint8_t i;
    if(!block(id,check_buf))return 0;
    for(i=0;i<16;i++)if(check_buf[i]!=wanted[i])break;
    if(i==16)return 1;
    if(!write_block(id,wanted)||!block(id,check_buf))return 0;
    for(i=0;i<16;i++){
        if(!id && !i){if(check_buf[0]!=4)return 0;}
        else if(check_buf[i]!=wanted[i])return 0;
    }
    return 1;
}
static uint8_t format_tag(void){
    uint8_t i;
    address=0x55;
    if(!block(0,head)||!block(0x38,tail))return 1;
    // Newer NT3H2111 deliveries use mapping version 1.1 (0x11) and may ship
    // with AUTH0=0xEE instead of 0xFF. AUTH0 > 0xEB disables password protection.
    if(head[0]!=4||head[12]!=0xe1||(head[13]!=0x10&&head[13]!=0x11)||
       head[14]!=0x6d||tail[15]<=0xeb)return 2;
    // Accept factory, writable, or interrupted after the dynamic block.
    if(!((head[10]==255&&head[11]==255&&head[15]==15)||
         (!head[10]&&!head[11]&&!head[15])))return 3;
    if(!((tail[8]==255&&tail[9]==63&&tail[10]==127)||
         (!tail[8]&&!tail[9]&&!tail[10])))return 4;
    if(tail[8]){
        tail[8]=tail[9]=tail[10]=0;
        if(!commit_tag(0x38,tail))return 5;
    }
    if(head[15]){
        head[0]=address<<1; // I2C write selects address, reads return UID0.
        head[10]=head[11]=head[15]=0;
        if(!commit_tag(0,head))return 6;
    }
    for(i=0;i<16;i++)empty_data[i]=0;
    // Empty NDEF record (TNF Empty) followed by the Type 2 terminator.
    empty_data[0]=3;empty_data[1]=3;empty_data[2]=0xd0;empty_data[5]=0xfe;
    if(!commit_tag(1,empty_data))return 7;
    empty_data[0]=empty_data[1]=empty_data[2]=empty_data[5]=0;
    for(i=2;i<=0x37;i++)if(!commit_tag(i,empty_data))return 8;
    for(i=0;i<8;i++)tail[i]=0;
    if(!commit_tag(0x38,tail))return 9;
    if(!block(0,check_buf)||check_buf[0]!=4)return 10;
    for(i=1;i<16;i++)if(check_buf[i]!=head[i])return 10;
    return 0;
}
