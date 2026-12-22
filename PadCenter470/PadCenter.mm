#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
#import <IOKit/IOKitLib.h>
#import <CoreGraphics/CoreGraphics.h>
#import <objc/message.h>
#import <xpc/xpc.h>
#include <dlfcn.h>
#include <algorithm>
#include "PadHID.hpp"
#include "Keys.hpp"
#include "TB710FUMotion.h"

using namespace pad;
#import "Appearance.h"
static double now(){return NSProcessInfo.processInfo.systemUptime;}
static int rotation(){return kb::normalizeRotationDeg((int)CGDisplayRotation(CGMainDisplayID()));}
static bool turn(int d) {
    CGDirectDisplayID screen=CGMainDisplayID();
    if (!screen || rotation()==d) return true;
    static auto lib=dlopen("/System/Library/PrivateFrameworks/SkyLight.framework/SkyLight",RTLD_LAZY);
    using Fn=CGError(*)(CGDirectDisplayID,uint32_t);
    static Fn f=lib?(Fn)dlsym(lib,"SLSSetDisplayRotation"):nullptr;
    if (f && f(screen,d)==kCGErrorSuccess) return true;
    [[NSBundle bundleWithPath:@"/System/Library/PrivateFrameworks/MonitorPanel.framework"] load];
    id mgr=[[NSClassFromString(@"MPDisplayMgr") alloc] init];
    if (![mgr respondsToSelector:@selector(displays)]) return false;
    NSArray *ds=((id(*)(id,SEL))objc_msgSend)(mgr,@selector(displays));
    id p=ds.firstObject;
    if (![p respondsToSelector:@selector(setOrientation:)]) return false;
    ((void(*)(id,SEL,int))objc_msgSend)(p,@selector(setOrientation:),d);
    return true;
}
static int ambient(int requested=-1){
    static auto lib=dlopen("/System/Library/PrivateFrameworks/DisplayServices.framework/DisplayServices",RTLD_LAZY);
    using Get=int(*)(uint32_t,bool*);
    using Set=int(*)(uint32_t,bool);
    static Get get=lib?(Get)dlsym(lib,"DisplayServicesAmbientLightCompensationEnabled"):nullptr;
    static Set set=lib?(Set)dlsym(lib,"DisplayServicesEnableAmbientLightCompensation"):nullptr;
    bool state=false;
    if (!get || (requested>=0 && (!set || set(CGMainDisplayID(),requested)))) return -1;
    return get(CGMainDisplayID(),&state)?-1:(int)state;
}
static int governor(){
    int m=-1;size_t n=sizeof(m);
    if (sysctlbyname("kern.tb710fu_power_mode",&m,&n,nullptr,0) || n!=sizeof(m) || !validMode(m)) return -1;
    return m;
}
static NSDictionary *battery(){
    io_service_t service=IOServiceGetMatchingService(kIOMainPortDefault,IOServiceMatching("IOPMPowerSource"));
    if (!service) return nil;
    CFMutableDictionaryRef dict=nullptr;
    IORegistryEntryCreateCFProperties(service,&dict,kCFAllocatorDefault,0);
    IOObjectRelease(service);
    return CFBridgingRelease(dict);
}
static int field(NSDictionary *p, NSString *key){
    id v=p[key];return [v isKindOfClass:NSNumber.class]?read32([v longLongValue]):missing;
}
static NSString *wattsLabel(double w){
    return std::isfinite(w)?[NSString stringWithFormat:@"%.2f W",std::abs(w)]:@"—";
}
static bool liveSession(){
    NSDictionary *q=CFBridgingRelease(CGSessionCopyCurrentDictionary());
    return q && [q[@"kCGSSessionOnConsoleKey"] boolValue] && ![q[@"CGSSessionScreenIsLocked"] boolValue];
}

@interface Trace:NSView
- (void)addSample:(double)v;
@end
@implementation Trace {
    double values[60];int used;
}
- (void)addSample:(double)v {
    if (used==60) {memmove(values,values+1,sizeof(double)*59);--used;}
    values[used++]=v;
    self.needsDisplay=YES;
}
- (void)drawRect:(NSRect)r{
    double w=self.bounds.size.width,h=self.bounds.size.height;
    [NSColor.separatorColor setStroke];
    [NSBezierPath strokeLineFromPoint:NSMakePoint(0,h/2) toPoint:NSMakePoint(w,h/2)];
    double maxW=4;
    for(int i=0;i<used;i++) if(std::isfinite(values[i])) maxW=std::max(maxW,std::abs(values[i]));
    for(int i=0;i<used;i++){
        double v=values[i];if(!std::isfinite(v)) continue;
        [(v<0?NSColor.systemOrangeColor:NSColor.systemGreenColor) setFill];
        double dy=v*(h/2-2)/maxW;
        NSRectFill(NSMakeRect((60-used+i)*w/60,h/2+std::min(dy,0.),w/60-2,std::max(1.,std::abs(dy))));
    }
}
@end
static kb::NormRect region(NSWindow *panel){
    if(!panel.isVisible) return {};
    NSRect f=panel.frame,s=NSScreen.screens.firstObject.frame;
    if(s.size.width<1 || s.size.height<1) return {};
    return {(NSMinX(f)-NSMinX(s))/s.size.width,(NSMaxY(s)-NSMaxY(f))/s.size.height,
            (NSMaxX(f)-NSMinX(s))/s.size.width,(NSMaxY(s)-NSMinY(f))/s.size.height};
}

@interface Controller:NSObject<NSApplicationDelegate>
@end
@implementation Controller {
    NSStatusItem *item;
    Glass *panel,*keyboard,*escapePad;
    Tile *track,*lock,*showKeys,*als,*modes[3],*stay;
    Trace *trace;
    NSTextField *message,*pct,*power,*adapter,*temp,*state,*fresh,*degree;
    NSMutableArray<Tile*> *buttons;
    Rotation rotator;
    Trial trial;
    Link link;
    dispatch_queue_t input;
    xpc_connection_t connection;
    uint64_t actionToken;
    int md,requestedMode,mods,lastAngle,alsState;
    BOOL atTop,locked,asleep,paused,inFlight,working,returnRequired,lastSentPad;
    uint64_t ioEpoch;
    double lastRead,until,lastChange,lastPoint;
    NSArray *prior;
    NSTimer *timer;
}
- (void)note:(NSString*)s{
    message.stringValue=s;until=now()+5;
}
- (void)applicationDidFinishLaunching:(NSNotification *)n{
    if([NSRunningApplication runningApplicationsWithBundleIdentifier:NSBundle.mainBundle.bundleIdentifier].count>1){
        [NSApp terminate:nil];return;
    }
    if ([NSFileManager.defaultManager fileExistsAtPath:
        [@"~/Library/LaunchAgents/local.unixnu470.sensors.plist" stringByExpandingTildeInPath]] ||
        [NSRunningApplication runningApplicationsWithBundleIdentifier:@"org.unixnu.OPDTouchControl"].count) {
        NSAlert *alert=[NSAlert new];
        alert.messageText=@"已有旋转助手";
        alert.informativeText=@"请先用配套的用户安装脚本切换 Sensors470，或退出 OPDTouchControl。避免两个助手同时修改屏幕方向。";
        [alert runModal];[NSApp terminate:nil];return;
    }
    input=dispatch_queue_create("local.unixnu470.pad.input",DISPATCH_QUEUE_SERIAL);
    lastAngle=-1;md=-1;requestedMode=-1;
    locked=[NSUserDefaults.standardUserDefaults boolForKey:@"RotationLock"];
    item=[NSStatusBar.systemStatusBar statusItemWithLength:NSVariableStatusItemLength];
    item.button.title=@"小新";item.button.target=self;item.button.action=@selector(toggle:);
    item.button.image=[NSImage imageWithSystemSymbolName:@"slider.horizontal.3" accessibilityDescription:@"小新控制中心"];
    item.button.imagePosition=NSImageLeading;
    panel=sheet(408,496);
    escapePad=sheet(122,54);
    tile(escapePad.body,NSMakeRect(5,5,112,44),@"恢复直触",self,@selector(track:),0).chosen=YES;
    NSView *v=panel.body;
    caption(v,@"小新 Pad",NSMakeRect(21,15,161,30),21,YES);
    degree=caption(v,@"",NSMakeRect(170,21,164,21),13);
    degree.alignment=NSTextAlignmentRight;
    tile(v,NSMakeRect(351,10,39,39),@"收起",self,@selector(toggle:),0,12,Action,@"xmark");
    module(v,NSMakeRect(14,56,380,172));
    caption(v,@"电池净功率",NSMakeRect(29,69,145,19),12);
    power=caption(v,@"—",NSMakeRect(27,86,190,40),29,YES);
    power.font=[NSFont monospacedDigitSystemFontOfSize:29 weight:NSFontWeightSemibold];
    pct=caption(v,@"—",NSMakeRect(200,70,179,22),15,YES);
    state=caption(v,@"读取中",NSMakeRect(200,96,179,22),13);
    state.alignment=pct.alignment=NSTextAlignmentRight;
    trace=[[Trace alloc] initWithFrame:NSMakeRect(30,129,348,40)];[v addSubview:trace];
    adapter=caption(v,@"",NSMakeRect(29,174,176,20),13);
    temp=caption(v,@"",NSMakeRect(205,174,174,20),13);
    temp.alignment=NSTextAlignmentRight;
    fresh=caption(v,@"",NSMakeRect(29,199,351,19),12);
    caption(v,@"性能模式",NSMakeRect(22,240,150,20),14,YES);
    module(v,NSMakeRect(14,266,380,50));
    for(int j=0;j<3;j++){
        int m=(int[]){1,0,2}[j];
        modes[m]=tile(v,NSMakeRect(18+j*124,270,124,42),@[@"均衡",@"省电",@"高性能"][m],
                      self,@selector(changeMode:),m,14,Mode,@[@"dial.medium",@"leaf",@"bolt.fill"][m]);
    }
    showKeys=tile(v,NSMakeRect(14,327,186,53),@"屏幕键盘",self,@selector(keys:),0,14,Feature,@"keyboard");
    track=tile(v,NSMakeRect(208,327,186,53),@"虚拟触控板",self,@selector(track:),0,14,Feature,@"rectangle.and.hand.point.up.left");
    lock=tile(v,NSMakeRect(14,388,186,53),@"锁定旋转",self,@selector(rotationLock:),0,14,Feature,@"lock.rotation");
    als=tile(v,NSMakeRect(208,388,186,53),@"自动亮度",self,@selector(ambient:),0,14,Feature,@"sun.max.fill");
    message=caption(v,@"正在连接输入设备",NSMakeRect(21,461,282,21),12);
    stay=tile(v,NSMakeRect(311,450,80,36),@"退出",self,@selector(finish:),0,13);
    NSNotificationCenter *ws=NSWorkspace.sharedWorkspace.notificationCenter;
    for(NSString *name in @[NSWorkspaceScreensDidSleepNotification,NSWorkspaceWillSleepNotification,
                          NSWorkspaceSessionDidResignActiveNotification])
        [ws addObserver:self selector:@selector(sleep:) name:name object:nil];
    for(NSString *name in @[NSWorkspaceScreensDidWakeNotification,NSWorkspaceDidWakeNotification,
                          NSWorkspaceSessionDidBecomeActiveNotification])
        [ws addObserver:self selector:@selector(wake:) name:name object:nil];
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(changed:)
           name:NSApplicationDidChangeScreenParametersNotification object:nil];
    timer=[NSTimer scheduledTimerWithTimeInterval:0.32 target:self selector:@selector(tick:) userInfo:nil repeats:YES];
    timer.tolerance=0.06;
    [self changed:nil];[self updateUI];
    if (![NSProcessInfo.processInfo.arguments containsObject:@"background"]) [self toggle:nil];
}
- (void)changed:(id)sender {
    NSRect f=NSScreen.screens.firstObject.visibleFrame;if(NSIsEmptyRect(f))return;
    CGFloat x=NSMaxX(f)-panel.frame.size.width-12;
    if(item.button.window) x=std::clamp(NSMidX(item.button.window.frame)-204,NSMinX(f)+10,std::max(NSMinX(f)+10,x));
    [panel setFrameTopLeftPoint:NSMakePoint(x,NSMaxY(f)-8)];
    [escapePad setFrameTopLeftPoint:NSMakePoint(NSMaxX(f)-130,NSMidY(f)+27)];
    if(keyboard.isVisible) [self placeKeys];
    lastAngle=rotation();lastRead=0;
    [self sync:0];
}
- (void)toggle:(id)sender {
    if(panel.isVisible && !trial.until) [panel orderOut:nil];
    else {
        [self changed:nil];[panel orderFrontRegardless];
        [self readPower];[self updateUI];
    }
    [self sync:0];
}
- (void)readPower {
    NSDictionary *d=battery();
    int voltage=field(d,@"Voltage"),ma=field(d,@"InstantAmperage"),t=field(d,@"Temperature");
    int usbv=field(d,@"Tb710fuUsbInputVoltageMv"),usbma=field(d,@"Tb710fuUsbInputCurrentMa");
    int ext=field(d,@"ExternalConnected"),chg=field(d,@"IsCharging"),p=field(d,@"CurrentCapacity");
    int suspended=field(d,@"Tb710fuUsbInputSuspended");
    double w=watts(voltage,ma),inputW=watts(usbv,usbma,true);
    NSArray *v=@[@(voltage),@(ma),@(t),@(usbv),@(usbma),@(ext),@(chg),@(p),@(suspended)];
    if (![prior isEqual:v]) {prior=v;lastChange=now();}
    power.stringValue=wattsLabel(w);power.textColor=(w>0?NSColor.systemGreenColor:NSColor.labelColor);
    NSString *dir=(!std::isfinite(w) || ma==0)?@"净功率未定":(ma<0?@"净放电":@"净充电");
    NSString *source=ext==1?(suspended==1?@"输入暂停":@"已接电"):(ext==0?@"电池供电":@"电源未知");
    pct.stringValue=[NSString stringWithFormat:@"%@   %@",p>=0&&p<=100?[NSString stringWithFormat:@"%d%%",p]:@"—",source];
    state.stringValue=ext==1 && chg==0 && ma<0 && ma!=missing?@"已接电，仍在放电":dir;
    adapter.stringValue=[@"USB 输入    " stringByAppendingString:ext==1?wattsLabel(inputW):@"—"];
    temp.stringValue=t>=-4000&&t<=9000?[NSString stringWithFormat:@"电池温度    %.1f °C",t/100.]:@"电池温度    —";
    if(now()-lastPoint>=0.9){[trace addSample:w];lastPoint=now();}
    fresh.stringValue=d?[NSString stringWithFormat:@"上充下放    ·    读数已保持 %d 秒",(int)(now()-lastChange)]:@"尚未读取到电池数据";
    int actual=governor();
    for(int i=0;i<3;i++){modes[i].chosen=i==actual;modes[i].enabled=actual>=0&&!working;}
    requestedMode=actual;
    alsState=ambient();als.chosen=alsState==1;als.enabled=alsState>=0;
}
- (void)changeMode:(Tile*)sender {
    int m=(int)sender.tag;
    if(working || !validMode(m) || m==governor())return;
    uint64_t token=++actionToken;
    working=YES;
    [self note:@"等待性能服务回读…"];
    for(auto &b:modes)b.enabled=NO;
    connection=xpc_connection_create_mach_service("local.unixnu470.padpower",dispatch_get_main_queue(),
                                                    XPC_CONNECTION_MACH_SERVICE_PRIVILEGED);
    if(!connection){working=NO;[self note:@"无法连接性能服务"];return;}
    xpc_connection_set_event_handler(connection,^(xpc_object_t){});
    xpc_connection_resume(connection);
    auto q=xpc_dictionary_create(nullptr,nullptr,0);
    xpc_dictionary_set_int64(q,"mode",m);
    xpc_connection_send_message_with_reply(connection,q,dispatch_get_main_queue(),^(xpc_object_t r){
        if(token!=self->actionToken || !self->working)return;
        self->working=NO;
        bool ok=xpc_get_type(r)==XPC_TYPE_DICTIONARY && xpc_dictionary_get_value(r,"error") &&
            xpc_dictionary_get_value(r,"actual") && xpc_dictionary_get_int64(r,"error")==0 &&
            xpc_dictionary_get_int64(r,"actual")==m && governor()==m;
        [self note:ok?@"驱动已确认模式":@"切换失败，请核对配套性能服务"];
        [self readPower];xpc_connection_cancel(self->connection);self->connection=nil;
    });
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,3*NSEC_PER_SEC),dispatch_get_main_queue(),^{
        if(token!=self->actionToken || !self->working)return;
        self->working=NO;xpc_connection_cancel(self->connection);self->connection=nil;
        [self readPower];[self note:@"服务响应超时，已重新读回"];
    });
}
- (void)ambient:(id)sender {
    int x=ambient();
    if (x<0 || ambient(!x)!=!x) [self note:@"系统自动亮度不可用"];
    [self readPower];
}
- (void)rotationLock:(id)sender {
    locked=!locked;
    [NSUserDefaults.standardUserDefaults setBool:locked forKey:@"RotationLock"];
    rotator={};[self updateUI];
}

- (void)updateUI {
    degree.stringValue=[NSString stringWithFormat:@"%d°   ·   %@",rotation(),locked?@"方向锁定":@"自动旋转"];
    lock.chosen=locked;lock.title=locked?@"已锁定方向":@"锁定旋转";
    track.chosen=md==tp::kModeTrackpad;
    track.title=(track.chosen || returnRequired)?@"恢复直接触控":@"虚拟触控板";
    track.enabled=(md>0 || returnRequired) && !inFlight;
    showKeys.enabled=md>0;showKeys.chosen=keyboard.isVisible;
    showKeys.title=keyboard.isVisible?@"收起键盘":@"屏幕键盘";
    stay.title=trial.until?@"保留":@"退出";
    stay.chosen=trial.until!=0;
    if (trial.until) message.stringValue=[NSString stringWithFormat:@"%d 秒后恢复直接触控",trial.seconds(now())];
    else if (now()>=until) message.stringValue=md<0?@"未连接板载 HID 控制器":
        (requestedMode<0?@"当前内核无性能模式接口":(track.chosen?@"已启用触控板  ·  可点按面板恢复":@"直触可用  ·  键盘使用当前输入法"));
}
- (void)sync:(int)target {
    if(asleep || paused)return;
    if(inFlight && !target)return;
    if(!panel.isVisible && md==tp::kModeTrackpad && !target) [escapePad orderFrontRegardless];
    else [escapePad orderOut:nil];
    inFlight=YES;
    const auto request=++ioEpoch;
    int angle=rotation();
    kb::NormRect a=region(keyboard),b=region(panel.isVisible?panel:escapePad);
    if(!keyboard.isVisible){a=b;b={};}
    dispatch_async(input,^{
        int result=self->link.sync(target,angle);
        bool rectOK=true;
        if(result==tp::kModeTrackpad) rectOK=self->link.rects(a,b,angle);
        else if(result>0 && (target || self->lastSentPad)) self->link.rects({},{},0);
        self->lastSentPad=result==tp::kModeTrackpad;
        if(!rectOK || (target==tp::kModeTrackpad && result<0)){
            result=self->link.sync(tp::kModeTouch,angle);
            self->link.release();
        }
        dispatch_async(dispatch_get_main_queue(),^{
            if (request!=self->ioEpoch)return;
            self->inFlight=NO;
            if(self->asleep || self->paused)return;
            self->md=result;
            if(target==tp::kModeTrackpad && result==tp::kModeTrackpad && rectOK){
                self->returnRequired=YES;self->trial.start(now());
            }
            if(!rectOK || (target && result!=target)) [self note:@"未确认切换，已请求直接触控"];
            if(result==tp::kModeTouch){
                [self->escapePad orderOut:nil];
                self->trial.stop();self->returnRequired=NO;
            }
            if(result<0 && self->keyboard.isVisible) [self hideKeys];
            [self updateUI];
        });
    });
}
- (void)track:(id)sender {
    if(md==tp::kModeTrackpad || returnRequired || sender==escapePad.body.subviews.firstObject){
        trial.stop();[self sync:tp::kModeTouch];
    } else {
        returnRequired=YES;
        [self sync:tp::kModeTrackpad];
    }
    [self updateUI];
}
- (void)finish:(id)sender {
    if(trial.until){trial.stop();[self note:@"已保留触控板模式"];[self updateUI];}
    else [NSApp terminate:nil];
}
- (void)tick:(id)sender {
    if(asleep)return;
    const double t=now();
    if(t>=lastRead+0.96 || !lastRead) {
        lastRead=t;
        if(!liveSession()){
            if(!paused){paused=YES;[self resetIO];}
            return;
        }
        paused=NO;
        if(trial.expired(t)){
            trial.stop();[self sync:tp::kModeTouch];
        } else if(returnRequired && md<0) [self sync:tp::kModeTouch];
        else [self sync:0];
        if(panel.isVisible){[self readPower];[self updateUI];}
    }
    if(paused)return;
    int actual=rotation();
    if(lastAngle!=actual) [self changed:nil];
    int req=rotator.demand(locked?-1:tbReadQuarterTurn(),actual,t,
                           locked || NSScreen.screens.count!=1 || trial.until!=0);
    if(req>=0 && !turn(req)) [self note:@"本次旋转未完成，会自动重试"];
}
- (void)placeKeys {
    NSRect vis=NSScreen.screens.firstObject.visibleFrame;
    CGFloat w=std::min(1080.,vis.size.width-16);
    CGFloat h=std::min(326.,std::max(220.,vis.size.height*0.345));
    [keyboard setFrame:NSMakeRect(NSMidX(vis)-w/2,atTop?NSMaxY(vis)-h-8:NSMinY(vis)+8,w,h) display:YES];
    int i=0,y=0;
    for(auto &row:rows) {
        double units=0;for(size_t j=0;j<row.count;j++) units+=row.keys[j].span;
        double step=(w-20)/units,x=10,rh=(h-20)/5.;
        for(size_t j=0;j<row.count;j++){
            double next=x+step*row.keys[j].span;
            Tile *button=buttons[i++];
            button.frame=NSMakeRect(round(x)+3,round(10+y*rh)+3,round(next)-round(x)-6,floor(rh)-6);
            x=next;
        }
        ++y;
    }
}
- (void)legends {
    int i=0;
    for(auto &row:rows)for(size_t j=0;j<row.count;j++){
        auto k=row.keys[j];
        auto button=buttons[i++];
        BOOL upper=k.code==ToTop?atTop:(mods&kb::kModLShift)!=0;
        button.title=[NSString stringWithUTF8String:(upper && k.upper)?k.upper:k.name];
        button.chosen=k.code<0 && k.code>=-8 && (mods & -k.code);
        button.icon=keyIcon(k.code,button.chosen);
        button.alternate=k.upper && k.code>=30 && k.code<=56?[NSString stringWithUTF8String:upper?k.name:k.upper]:nil;
        button.quiet=(k.code>=79 && k.code<=82) || k.code<0 || k.code==40 || k.code==41 || k.code==42 || k.code==43;
        button.needsDisplay=YES;
    }
}
- (void)hideKeys {
    mods=0;[keyboard orderOut:nil];[self updateUI];
    dispatch_async(input,^{self->link.release();});
}
- (void)keys:(id)sender {
    if(keyboard.isVisible){[self hideKeys];[self sync:0];return;}
    if(!keyboard) {
        keyboard=sheet(990,300);
        buttons=[NSMutableArray array];
        for(auto &row:rows)for(size_t j=0;j<row.count;j++){
            const auto k=row.keys[j];
            [buttons addObject:tile(keyboard.body,NSZeroRect,@"",self,@selector(key:),k.code,k.code<0 || k.code==41 || k.code==44?14:19,Keycap)];
        }
    }
    mods=0;[self legends];[self placeKeys];[keyboard orderFrontRegardless];
    if (!trial.until) [panel orderOut:nil];
    [self sync:0];[self updateUI];
}
- (void)key:(Tile*)sender {
    int code=(int)sender.tag;
    if(code==Hide){[self hideKeys];[self sync:0];return;}
    if(code==ToTop){atTop=!atTop;[self placeKeys];[self legends];[self sync:0];return;}
    if(code<0 && code>=-8){mods^=-code;[self legends];return;}
    int flags=mods;mods=0;[self legends];
    if(code==ToggleIME){flags=kb::kModLCtrl;code=44;}
    if(code<=0 || code>255 || paused || asleep || !liveSession())return;
    pid_t target=NSWorkspace.sharedWorkspace.frontmostApplication.processIdentifier;
    if (target<=0 || target==getpid()) {NSBeep();return;}
    dispatch_async(input,^{
        if (NSWorkspace.sharedWorkspace.frontmostApplication.processIdentifier!=target || !liveSession()) return;
        if (!self->link.stroke((uint8_t)flags,(uint8_t)code)) {
            dispatch_async(dispatch_get_main_queue(),^{
                [self hideKeys];[self note:@"键盘发送失败，已释放按键"];[self->panel orderFrontRegardless];
            });
        }
    });
}
- (void)resetIO {
    ++ioEpoch;inFlight=NO;[escapePad orderOut:nil];
    [panel orderOut:nil];[self hideKeys];trial.stop();
    BOOL restore=returnRequired;int angle=rotation();
    dispatch_sync(input,^{
        if(restore)self->link.sync(tp::kModeTouch,angle);
        self->link.release();self->link.close();
    });
    md=-1;returnRequired=NO;rotator={};
}
- (void)sleep:(id)sender{asleep=YES;[self resetIO];}
- (void)wake:(id)sender{asleep=NO;lastRead=0;lastAngle=-1;}
- (void)applicationWillTerminate:(NSNotification*)n{
    [timer invalidate];if(input)[self resetIO];if(connection)xpc_connection_cancel(connection);
}
@end

int main(int argc,const char **argv) {
    @autoreleasepool{
        NSApplication *app=NSApplication.sharedApplication;
        [app setActivationPolicy:NSApplicationActivationPolicyAccessory];
        __attribute__((objc_precise_lifetime)) Controller *controller=[Controller new];
        app.delegate=controller;
        [app run];
    }
    return 0;
}
