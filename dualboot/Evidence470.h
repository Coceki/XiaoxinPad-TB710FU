/* Read-only policy. Kernel-owned inputs must be copied under a boot lock.
 * A trusted authority would have to independently identify this boot and its
 * physical slot, not act as a signer of arbitrary caller-provided bytes.
 * No real authority is provisioned, no "verified" field is injected into XNU.
 */
#ifndef RTC_EVIDENCE_470
#define RTC_EVIDENCE_470
#include "Gate.h"
struct Evidence470 {
    unsigned char observation[72], source[64];
    char kernel[37];
};
static inline int equal470(const unsigned char *p,const unsigned char *q,unsigned n) {
    for(unsigned i=0;i<n;i++) if(p[i]!=q[i])return 0;
    return 1;
}
static inline int clean470(const unsigned char *p,unsigned n) {
    for(unsigned i=0;i<n;i++) if(p[i])return 0;
    return 1;
}
static inline int consistent470(const struct Evidence470 *e,const char *session,
                                const char *pinnedKernel,const unsigned char *claims) {
    if(!e || !claims || !tbo_session(session) || !tbo_session(pinnedKernel) ||
       !equal470((const unsigned char *)e->kernel,(const unsigned char *)pinnedKernel,37))return 0;
    const unsigned char *o=e->observation,*s=e->source;
    if(!equal470(o,(const unsigned char *)"TBO1H\0\0",8) ||
       !equal470(s,(const unsigned char *)"TBI1@\0\0",8) ||
       !equal470(o+8,(const unsigned char *)session,37) || !equal470(s+8,o+8,37) ||
       !clean470(o+45,3) || !clean470(s+45,3) || o[48]!=8 ||
       !clean470(o+49,7) || !clean470(o+57,3) || !clean470(o+61,11))return 0;
    // Corroborate this tablet's fallback Mint and a bootable, pending B.
    // A status or B state change always requires a fresh measurement.
    if(o[56]!=0x72 || (o[60]&0xc7)!=0x07 || !(o[60]&0x38))return 0;
    return tbo_valid(s+48) && s[52]==2 && s[53]==2 && equal470(s+48,claims,16);
}
static inline void bind470(unsigned char *d,const struct Evidence470 *e) {
    for(unsigned i=0;i<72;i++)d[256+i]=e->observation[i];
    for(unsigned i=0;i<64;i++)d[328+i]=e->source[i];
    for(unsigned i=0;i<37;i++)d[392+i]=(unsigned char)e->kernel[i];
}
static inline int current470(const unsigned char *d,const struct Evidence470 *e) {
    return e && equal470(d+256,e->observation,72) && equal470(d+328,e->source,64) &&
           equal470(d+392,(const unsigned char *)e->kernel,37);
}
#endif
