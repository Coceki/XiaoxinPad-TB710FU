/* Common wire format. Origin claims are informational, never boot authorization. */
#ifndef TB470_GATE_H
#define TB470_GATE_H
#define TB470_KEY "tb710fu-slot-v1"
#define TB470_N 16
#define TB470_SIZE 72
#define TB470_IDSIZE 64

/* Byte 4 = FDT bootargs. Byte 5 = Android bootconfig. Each is
 * 0 absent, 1 _a, 2 _b, 3 malformed/conflicting. Byte 6 = volume bound.
 * The complement detects accidental damage only. No authenticity claim. */
static inline void tbo_seal(unsigned char *d,unsigned a,unsigned b) {
    d[0]='T';d[1]='B';d[2]='S';d[3]=1;
    d[4]=(unsigned char)a; d[5]=(unsigned char)b; d[6]=1; d[7]=TB470_N;
    for(unsigned i=0;i<8;i++) d[i+8]=(unsigned char)~d[i];
}
static inline int tbo_valid(const unsigned char *d) {
    if (!d || d[0]!='T' || d[1]!='B' || d[2]!='S' || d[3]!=1 ||
        d[4]>3 || d[5]>3 || d[6]!=1 || d[7]!=TB470_N) return 0;
    for(unsigned i=0;i<8;i++) if (((unsigned)d[i]^d[i+8])!=255) return 0;
    return 1;
}
static inline unsigned tbo_decide(const unsigned char *d) {
    if (!tbo_valid(d)) return 0;
    if (d[4]==3 || d[5]==3 || (d[4] && d[5] && d[4]!=d[5])) return 3;
    return d[4]?d[4]:d[5];
}
static inline int tbo_session(const char *p) {
    unsigned nz=0;
    if(!p) return 0;
    for(unsigned i=0;i<36;i++) {
        char c=p[i];
        if(i==8||i==13||i==18||i==23) {if(c!='-') return 0; continue;}
        if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F'))) return 0;
        nz|=(c!='0');
    }
    return nz && p[36]==0;
}
#endif
