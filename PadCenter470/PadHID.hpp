#pragma once
#include "Core.hpp"
#include <IOKit/hid/IOHIDManager.h>
#include <unistd.h>

// All calls are made on a private serial queue. Only the board's control
// feature device is opened. Keyboard/touch input streams are never observed.
namespace pad {
class Link {
    IOHIDDeviceRef dev=nullptr;
    IOHIDManagerRef manager=nullptr;
    int lastRot=-1;
    template<size_t N> bool send(const std::array<uint8_t,N> &p) {
        if (!dev) return false;
        auto sendAt=[&](size_t skip){
            return IOHIDDeviceSetReport(dev,kIOHIDReportTypeFeature,p[0],
                                       p.data()+skip,N-skip)==kIOReturnSuccess;
        };
        return sendAt(0) || sendAt(1);
    }
    bool connect() {
        if (dev) return true;
        IOHIDManagerRef m=IOHIDManagerCreate(kCFAllocatorDefault,kIOHIDOptionsTypeNone);
        if (!m) return false;
        NSDictionary *match=@{@(kIOHIDVendorIDKey):@0x27c6,@(kIOHIDProductIDKey):@0x9969};
        IOHIDManagerSetDeviceMatching(m,(__bridge CFDictionaryRef)match);
        if (IOHIDManagerOpen(m,kIOHIDOptionsTypeNone)!=kIOReturnSuccess) {CFRelease(m);return false;}
        CFSetRef set=IOHIDManagerCopyDevices(m);
        if (set && CFSetGetCount(set)==1) {
            const void *v=nullptr;
            CFSetGetValues(set,&v);
            auto d=(IOHIDDeviceRef)v;
            CFRetain(d);dev=d;
        }
        if (set) CFRelease(set);
        if (dev) manager=m;
        else {IOHIDManagerClose(m,kIOHIDOptionsTypeNone);CFRelease(m);}
        return dev!=nullptr;
    }
    bool read(Control &c) {
        TouchPacket buf{};
        CFIndex n=buf.size();
        if (!connect()) return false;
        if (IOHIDDeviceGetReport(dev,kIOHIDReportTypeFeature,tp::kTouchCtrlReportId,
                                 buf.data(),&n)==kIOReturnSuccess && parse(buf.data(),n,c)) return true;
        close();
        return false;
    }
public:
    void close() {
        if (manager) {IOHIDManagerClose(manager,kIOHIDOptionsTypeNone);CFRelease(manager);manager=nullptr;}
        if (dev) {CFRelease(dev);dev=nullptr;}
        lastRot=-1;
    }
    int sync(int mode,int degrees) {
        Control c{};
        if (!read(c)) return -1;
        if (mode || degrees!=lastRot) {
            if (!send(touch(c,mode,degrees)) || !read(c) ||
                (mode && c.mode!=(uint32_t)mode) || c.cfg.displayRotation!=degrees/90) {
                lastRot=-1;return -1;
            }
            lastRot=degrees;
        }
        return (int)c.mode;
    }
    bool rects(kb::NormRect primary,kb::NormRect secondary,int degrees) {
        return send(zone(primary,degrees)) && send(zone(secondary,degrees,true));
    }
    bool stroke(uint8_t mods,uint8_t key) {
        if (!dev) return false;
        bool down=send(tap(mods,key));
        usleep(12500);
        bool up=send(clear());
        if (!up) up=send(clear());
        return down && up;
    }
    void release() {
        if (!dev) return;
        send(clear());
        rects({},{},0);
    }
};
}
