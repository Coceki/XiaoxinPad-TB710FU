// TB710FU 470 PMK8550, SID 0, RTC PPID 0x061. Observer transactions only.
// Offset is zero unless this board's counter is independently calibrated.
// The Android time_daemon files, alarm, clock registers and SDAM remain untouched.
struct Rtc470 {
    enum { OK=0, MAP=1, APID=2, CONTROL=3, STOPPED=4, IO=5, CARRY=6,
           BEFORE=7, FUTURE=8, BUSY=9, DISCONTINUITY=10 };
    int apid;
    unsigned ready,busy,calls,rc,raw,baseRaw;
    uint64_t baseNs;
    static constexpr int64_t offsetSeconds=0;
    int attach(const tb710fu_spmi *bus) {
        apid=-1;
        if(tb710fu_spmi_find_apid(bus,0x061u,&apid) || apid<0) return APID;
        ready=1;
        return OK;
    }
    int sample(const tb710fu_spmi *bus,uint32_t *seconds) const {
        uint8_t ctl=0;
        if(!ready || tb710fu_spmi_read8(bus,apid,0x46,&ctl)) return CONTROL;
        if(!(ctl&0x80u)) return STOPPED;
        for(unsigned attempt=0;attempt<3;++attempt) {
            uint8_t b[4]={},verify=0;
            for(unsigned i=0;i<4;++i)
                if(tb710fu_spmi_read8(bus,apid,(uint8_t)(0x48u+i),b+i)) return IO;
            if(tb710fu_spmi_read8(bus,apid,0x48,&verify)) return IO;
            // Even a one-second increment repeats the sample.
            if(b[0]!=verify) continue;
            *seconds=(uint32_t)b[0] | ((uint32_t)b[1]<<8) |
                ((uint32_t)b[2]<<16) | ((uint32_t)b[3]<<24);
            return OK;
        }
        return CARRY;
    }
    static int convert(uint32_t sec,int64_t shift,uint64_t floor,uint64_t *out) {
        if(!sec || sec==0xffffffffu || shift < -4294967295LL || shift>4294967295LL)
            return DISCONTINUITY;
        int64_t adjusted=(int64_t)sec+shift;
        if(adjusted<1672531200LL || (uint64_t)adjusted<floor) return BEFORE;
        if(adjusted>=4102444800LL || (floor && (uint64_t)adjusted-floor>5ull*366*86400)) return FUTURE;
        *out=(uint64_t)adjusted;
        return OK;
    }
    // Called outside the calendar lock. No waits, remapping or allocations.
    int read(const tb710fu_spmi *bus,uint64_t floor,uint64_t *out) {
        __atomic_add_fetch(&calls,1u,__ATOMIC_RELAXED);
        if(__atomic_exchange_n(&busy,1u,__ATOMIC_ACQUIRE))return BUSY;
        uint32_t sec=0;
        int result=sample(bus,&sec);
        if(!result){
            __atomic_store_n(&raw,sec,__ATOMIC_RELAXED);
            if(sec<baseRaw || sec-baseRaw>5ull*366*86400)result=DISCONTINUITY;
            else result=convert(sec,offsetSeconds,floor,out);
        }
        __atomic_store_n(&rc,(unsigned)result,__ATOMIC_RELAXED);
        __atomic_store_n(&busy,0u,__ATOMIC_RELEASE);
        return result;
    }
};
