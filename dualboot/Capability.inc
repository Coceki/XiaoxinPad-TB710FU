// Cold only, after a verified RO2 sample. No user input; never change any attribute.
// All commands share the original time budget and slot ownership. A completed
// negative reply suppresses this sample. A transport fault keeps the host isolated.
struct Facts470 {
    uint8_t id, one[255], two[255], cache[12];
};
static Facts470 capture470[2];
static bool inspect470(Facts470 &f,unsigned k) {
    if(k>=8 || issued470!=6+k || !safe470() || &f!=capture470+k/4)return false;
    auto s=ufsSlot(probeSlot470);
    unsigned op=k%4;
    uint64_t until=0,accept=0;
    uint32_t status=15;
    // Do not start optional work if less than 50 ms of the global budget remains.
    clock_interval_to_deadline(50000,kMicrosecondScale,&accept);
    if(accept>=end470 || !safe470())return false;
    ++issued470;
    if(op==3) {
        // MODE SENSE(10), DBD, current caching page; header + first 4 bytes only.
        // No MODE SELECT and no cache synchronization anywhere in this path.
        const uint8_t mode[10]={0x5a,8,8,0,0,0,0,0,12,0};
        if(hostScsiIssue(s,4,mode,10,2,12,100000,&until,&status,nullptr,0,nullptr)!=kIOReturnSuccess ||
           hostScsiAwait(s,4,12,until<end470?until:end470,&status,nullptr,2)!=kIOReturnSuccess ||
           status || !safe470() || mach_absolute_time()>=accept)return false;
        const uint8_t *r=s.ucd+kRspOffset,*p=s.data;
        if(r[10] || r[11] || r[1] || loadBe32(r+12))return false;
        unsigned bytes=2+((unsigned(p[0])<<8)|p[1]);
        if(bytes<12 || p[2] || (p[3]&~0x90u) || p[4] || p[5] || p[6] || p[7] ||
           (p[8]&0x7fu)!=8 || p[9]<2 || bytes!=10u+p[9])return false;
        memcpy(f.cache,p,12);
        return true;
    }
    if(!hostClearUcd(s))return false;
    uint8_t *c=s.ucd;
    c[0]=0x16;c[3]=uint8_t(s.entry);c[5]=1; // standard read
    // QUERY READ ATTRIBUTE (boot LU enable) or READ DESCRIPTOR (unit 1/2).
    c[12]=op?1:3;c[13]=op?2:0;c[14]=uint8_t(op);c[19]=op?255:0;
    if(!safe470() || hostIssue(s,0,0,100000,&until,&status)!=kIOReturnSuccess ||
       hostAwait(s,0,until<end470?until:end470,&status)!=kIOReturnSuccess ||
       hostResponseHeader(s,0x36,0,uint8_t(s.entry))!=kIOReturnSuccess || !safe470())return false;
    const uint8_t *r=c+kRspOffset;
    if(r[12]!=(op?1:3)||r[13]!=(op?2:0)||r[14]!=op||r[15]){
        (void)hostProtocolError(5);return false;
    }
    if(r[1]||r[6]||r[7]||mach_absolute_time()>=accept)return false;
    unsigned n=(unsigned(r[10])<<8)|r[11];
    if(!op) {
        unsigned id=loadBe32(r+20);
        if(n||r[18]||r[19]||!id||id>2)return false;
        f.id=uint8_t(id);
        return true;
    }
    auto d=r+32;
    if(n<35||n>=255||n!=d[0]||d[1]!=2||d[2]!=op||d[3]!=1||
       (d[4]!=1&&d[4]!=2)||d[10]!=12||loadBe32(d+11)||loadBe32(d+15)!=5120)return false;
    memcpy(op==1?f.one:f.two,d,n);
    return true;
}
// Only these summary fields leave the private buffer. The final bytes are
// reserved, including the verified source and durability fields, always zero.
static void diagnose470(uint8_t *out) {
    out[0]=1;
    if(scratch470.descriptor[0][4] || scratch470.descriptor[0][5]>2)return;
    for(unsigned i=0;i<8;i++) {
        if(!inspect470(capture470[i/4],i)){
            out[0]=uint8_t(2+i%4);
            return;
        }
    }
    auto &f=capture470[0];
    if(!safe470() || !observe::same(capture470,capture470+1,sizeof f) || f.one[4]==f.two[4]){
        out[0]=6;return;
    }
    out[0]=7;out[1]=f.id;out[2]=f.one[4];out[3]=f.two[4];
    out[4]=f.id==f.one[4]?1:2; // selector maps to this LU now, not proof of origin
    out[5]=scratch470.descriptor[0][5];
    out[6]=(f.cache[3]>>7)&1;out[7]=(f.cache[3]>>4)&1;out[8]=(f.cache[10]>>2)&1;
}
