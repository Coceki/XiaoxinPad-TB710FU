// Published only under the existing RO2 release/acquire handshake.
static unsigned char tb470_facts[16];
void tb470_submit_facts(const unsigned char *p);
void tb470_submit_facts(const unsigned char *p) {
    if(__atomic_load_n(&tb470_phase,__ATOMIC_ACQUIRE)!=1 || !p || !p[0] || p[0]>7)return;
    if(p[0]==7) {
        if((p[1]!=1&&p[1]!=2)||(p[2]!=1&&p[2]!=2)||(p[3]!=1&&p[3]!=2)||p[2]==p[3]||
           p[4]!=(p[1]==p[2]?1:2)||p[5]>2||p[6]>1||p[7]>1||p[8]>1)return;
    }
    for(unsigned i=p[0]==7?9:1;i<16;++i)if(p[i])return;
    for(unsigned i=0;i<16;++i)tb470_facts[i]=p[i];
}
static int
tb470_caps SYSCTL_HANDLER_ARGS
{
    (void)oidp; (void)arg1; (void)arg2;
    if(req->newptr||req->newlen)return EPERM;
    if(!tbo_session(bootsessionuuid_string))return EAGAIN;
    unsigned char out[64]={'T','B','C','1',64};
    for(unsigned i=0;i<37;++i)out[8+i]=(unsigned char)bootsessionuuid_string[i];
    if(__atomic_load_n(&tb470_phase,__ATOMIC_ACQUIRE)==2 &&
       tb470_same(tb470_report+8) && tb470_report[48]==8) {
        for(unsigned i=0;i<16;++i)out[48+i]=tb470_facts[i];
    }
    return SYSCTL_OUT(req,out,sizeof(out));
}
#ifndef TB470_HOST_TEST
SYSCTL_PROC(_kern, OID_AUTO, tb710fu_ufs_caps_v1, CTLTYPE_OPAQUE|CTLFLAG_RD|CTLFLAG_LOCKED,
    0,0,tb470_caps,"S,tb470_caps","Read-only boot LU selection and advertised cache settings");
#endif
