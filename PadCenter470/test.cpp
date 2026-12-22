#include "Core.hpp"
#include "Keys.hpp"
#include <cassert>
#include <cstdio>
using namespace pad;
int main() {
    static_assert(kb::kSensorWidth==3200 && kb::kSensorHeight==2000);
    unsigned keys=0,packets=0,bounds=0;
    bool seen[256]={};
    for(auto &row:rows) for(size_t i=0;i<row.count;i++){
        int k=row.keys[i].code;
        if(k<0)continue;
        assert(k>0 && k<256 && !seen[k]);seen[k]=true;
        ++keys;
        for(unsigned mask=0;mask<16;++mask) {
            auto pkt=tap(mask,k);kb::KbdInjectDecoded d{};
            assert(kb::decodeKbdInjectReport(pkt.data(),d));
            assert(d.op==kb::kKbdOpSetKeyState && d.mods==mask && d.keys[0]==k && !d.keys[1]);
            pkt[4]^=1;assert(!kb::decodeKbdInjectReport(pkt.data(),d));++packets;
        }
    }
    for(int i=4;i<=49;++i) assert(seen[i]);
    kb::KbdInjectDecoded released{};
    assert(kb::decodeKbdInjectReport(clear().data(),released) && released.op==kb::kKbdOpClearAll);
    for(int angle:{0,90,180,270}){
        for(bool secondary:{false,true}) {
            auto p=zone({0,.75,1,1},angle,secondary);
            kb::KbdInjectDecoded d{};assert(kb::decodeKbdInjectReport(p.data(),d));
            assert(d.op==kb::kKbdOpSetDirectRect && (d.rectFlags&3)==angle/90);
            assert(!!(d.rectFlags&kb::kKbdRectFlagSecondary)==secondary);
            auto r=d.rect;
            if(angle==0)assert(r.y0>=1498 && r.y1==1999 && r.x0==0 && r.x1==3199);
            if(angle==90)assert(r.x0>=2398 && r.x1==3199 && r.y0==0 && r.y1==1999);
            if(angle==180)assert(r.y0==0 && r.y1<=501);
            if(angle==270)assert(r.x0==0 && r.x1<=801);
            auto empty=zone({},angle,secondary);
            assert(kb::decodeKbdInjectReport(empty.data(),d) && !kb::packDirectRect(d.rect));
            ++bounds;
        }
        TouchPacket buf{};
        tp::encodeTouchControlReport(1,51,tp::defaultGestureConfig(),7,buf.data());
        Control c{},d{};assert(parse(buf.data(),buf.size(),c));
        assert(parse(buf.data()+1,buf.size()-1,c));
        assert(!parse(buf.data(),buf.size()-2,c));
        for(int m:{0,1,4}){
            auto t=touch(c,m,angle);
            assert(tp::decodeTouchControlReport(t.data(),c.cfg,d));
            assert(d.mode==(m?unsigned(m):1u) && d.cfg.displayRotation==angle/90);
            assert(!(d.applyMask&tp::kCtrlApplyConfig) && !d.cfg.directTouchKernelRotate);
            assert(!!(d.applyMask&tp::kCtrlApplyMode)==!!m);
            t[3]^=1;assert(!tp::decodeTouchControlReport(t.data(),c.cfg,d));
        }
    }
    Rotation g;
    assert(g.demand(1,0,1,false)<0 && g.demand(1,0,1.3,false)<0);
    assert(g.demand(1,0,1.6,false)==90 && g.demand(1,0,2,false)<0);
    assert(g.demand(1,0,4,false)==90 && g.demand(1,90,7,false)<0);
    for(int i=0;i<20;++i) assert(g.demand(3,0,8+i,true)<0);
    assert(g.demand(3,0,30,false)<0 && g.demand(-1,0,31,false)<0);
    assert(g.demand(3,0,32,false)<0);
    Trial safety;safety.start(5);assert(safety.seconds(5)==15 && !safety.expired(19.99) && safety.expired(20));
    safety.stop();assert(!safety.expired(100));
    assert(read32(4294965405LL)==-1891 && read32(-1891)==-1891);
    assert(std::abs(watts(3803,-1891)+7.191473)<.000001);
    assert(watts(5000,1400,true)==7. && std::isnan(watts(0,100)) &&
           std::isnan(watts(5000,-1,true)) && std::isnan(watts(missing,100)));
    for(int m=0;m<3;++m)assert(authorized(501,501,m));
    assert(!authorized(501,502,0) && !authorized(0,0,1) && !authorized(501,501,-1)
         && !authorized(501,501,3) && !authorized(501,501,INT64_MAX));
    printf("OK keys=%u strokes=%u touchZones=%u orientations=4 modes=3 signedPower=ok lock=ok timeout=ok\n",keys,packets,bounds);
}
