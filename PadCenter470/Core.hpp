// TB710FU user interface policies, independent of AppKit.
#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include "Opd2515TouchGesture.h"
#include "Opd2515KbdProto.h"

namespace pad {
namespace kb = opd2515_kbd;
namespace tp = opd2515_touch;
using KeyPacket = std::array<uint8_t,kb::kKbdInjectReportLen>;
using TouchPacket = std::array<uint8_t,tp::kTouchCtrlReportLen>;
using Control = tp::TouchControlDecoded;
inline KeyPacket tap(uint8_t mods,uint8_t code) {
    KeyPacket p{};
    kb::encodeKbdSetKeyState(mods,&code,1,p.data());
    return p;
}
inline KeyPacket clear() {
    KeyPacket p{};
    kb::encodeKbdClearAll(p.data());
    return p;
}
inline KeyPacket zone(kb::NormRect n,int degrees,bool secondary=false) {
    auto box = kb::logicalRectToSensorRect(n,degrees);
    uint8_t flags = kb::normalizeRotationDeg(degrees)/90;
    if (secondary) flags |= kb::kKbdRectFlagSecondary;
    KeyPacket p{};
    kb::encodeKbdSetDirectRect(box,flags,p.data());
    return p;
}
inline bool parse(const uint8_t *bytes,size_t count, Control &c) {
    TouchPacket p{};
    if (count==p.size()) memcpy(p.data(),bytes,count);
    else if (count==p.size()-1) {
        p[0]=tp::kTouchCtrlReportId;
        memcpy(p.data()+1,bytes,count);
    } else return false;
    return tp::decodeTouchControlReport(p.data(),tp::defaultGestureConfig(),c) &&
        (c.applyMask & tp::kCtrlApplyMode) && c.mode>=1 && c.mode<=4;
}
// Do not overwrite the trackpad configuration or set kernel-side direct rotation.
inline TouchPacket touch(const Control &c,uint32_t mode,int degrees) {
    TouchPacket p{};
    auto cfg=c.cfg;
    cfg.displayRotation=kb::normalizeRotationDeg(degrees)/90;
    uint8_t mask=tp::kCtrlApplyRotation;
    if (mode) mask|=tp::kCtrlApplyMode;
    tp::encodeTouchControlReport(mode?mode:c.mode,c.modeSeq,cfg,mask,p.data());
    return p;
}
struct Rotation {
    int last=-1,stable=0;
    double next=0;
    int demand(int turn,int current,double now,bool paused) {
        if (paused || turn<0 || turn>3) {last=-1;stable=0;return -1;}
        if (turn!=last) {last=turn;stable=0;}
        if (stable<3) ++stable;
        if (stable<3 || turn*90==current || now<next) return -1;
        next=now+2;
        return turn*90;
    }
};
constexpr int missing = INT32_MIN;
inline int read32(int64_t v) {
    if (v<INT32_MIN || v>UINT32_MAX) return missing;
    return static_cast<int32_t>(static_cast<uint32_t>(v));
}
inline double watts(int mv,int ma,bool usb=false) {
    if (mv<=0 || mv>50000 || ma==missing || ma< -30000 || ma>30000 ||
        (usb && ma<0)) return NAN;
    return mv*double(ma)/1e6;
}
inline bool validMode(int64_t m) {return m>=0 && m<=2;}
inline bool authorized(unsigned user,unsigned console,int64_t mode) {
    return validMode(mode) && user>=501 && user!=UINT32_MAX && user==console;
}
struct Trial {
    double until=0;
    void start(double now) {until=now+15;}
    int seconds(double now) const {return int(std::ceil(std::fmax(0.,until-now)));}
    bool expired(double now) const {return until && now>=until;}
    void stop() {until=0;}
};
}
