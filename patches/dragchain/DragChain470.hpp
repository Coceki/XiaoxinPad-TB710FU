// Retain a logical contact across at most three missing polls. Only the direct
// touch loop owns this state. Do not synthesize location, pressure or timestamps.
struct DragChain470 {
    enum Action { Pass, Hold, Continue, Renumber, End };
    uint64_t last, motion, firstMissing;
    int32_t x,y,dx,dy;
    uint8_t raw,hid,gaps,streak;
    bool releasePending;
    bool mapped() const {return raw && hid && raw!=hid;}
    bool held() const {return gaps || mapped() || releasePending;}
    void reset(){*this=DragChain470{};}
    // A decoded single point can hide an explicit up or another malformed
    // digit. A transition must have exactly one unambiguous moving slot.
    static bool solo(const uint8_t *b,unsigned id) {
        unsigned found=0;
        for(unsigned i=0;i<10;i++) {
            unsigned h=b[6*i];
            if(!h || h==255) continue;
            if(!id || h!=(id*8u+2u) || found) return false;
            found++;
        }
        return found==(id?1u:0u);
    }
    void remember(uint64_t t,unsigned phys,unsigned logical,int32_t px,int32_t py) {
        const int32_t vx=px-x,vy=py-y,r=vx*vx+vy*vy;
        if(!hid || hid!=logical || t<=last || t-last>12000000ull) {
            motion=0;streak=0;
        } else if(r>=36 && r<=320*320) {
            bool aligned=motion && t-motion<=14000000ull && vx*dx+vy*dy>0;
            streak=aligned?2:1;
            motion=t;dx=vx;dy=vy;
        } else if(r>4 || !motion || t-motion>6000000ull) {
            motion=0;streak=0;
        }
        // Exact repeats do not give a stale velocity a new timestamp.
        x=px;y=py;last=t;raw=(uint8_t)phys;hid=(uint8_t)logical;gaps=0;
    }
    Action decide(bool direct,unsigned prev,uint64_t t,unsigned n,
                  unsigned id,int32_t px,int32_t py,const uint8_t *b) const {
        if(releasePending) return End;
        if(!direct || !hid || prev!=hid || t<=last || n>1)
            return held()?End:Pass;
        bool moving=motion && t-motion<=14000000ull && streak;
        if(gaps && (t<=firstMissing || t-firstMissing>8000000ull)) return End;
        if(!n) {
            if(solo(b,0) && moving && gaps<3 && t-last<=9000000ull &&
               (gaps || t-motion<=8000000ull)) return Hold;
            return End;
        }
        const bool changed=id!=raw;
        if(!gaps && !changed) {
            if(mapped() && (!solo(b,id) || t-last>12000000ull)) return End;
            return Pass;
        }
        if(!moving || !id || t-last>12000000ull || !solo(b,id)) return End;
        int32_t vx=px-x,vy=py-y;
        int32_t dot=vx*dx+vy*dy,cross=vx*dy-vy*dx;
        int32_t r=vx*vx+vy*vy;
        if(dot<=0 || r>320*320) return End;
        if(changed) {
            // Stronger gate for a new controller ID. Require two aligned moves,
            // a forward cone and a displacement compatible with recent speed.
            if(streak<2 || cross>dot || cross < -dot ||
               (!gaps && (t-last>6000000ull || t-motion>8000000ull))) return End;
            int32_t speed=(dx<0?-dx:dx)+(dy<0?-dy:dy);
            int32_t limit=24+speed*(3+2*gaps);
            if(r>limit*limit || r<4) return End;
            return Renumber;
        }
        return Continue;
    }
};
