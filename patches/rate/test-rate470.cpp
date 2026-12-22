#include <cassert>
#include <cstdio>
#include <cstdint>
using thread_call_param_t=void*;
using thread_call_t=void(*)(void*,void*);
constexpr int THREAD_CALL_PRIORITY_KERNEL=0,THREAD_CALL_OPTIONS_ONCE=1;
static unsigned panel=144, calls=0;
static int gBlankDesired=1;
static bool gVblankActive=true, off=false, pending=false;
static void clock_interval_to_deadline(unsigned ms,unsigned,uint64_t* t){*t=ms;}
static void thread_call_enter_delayed(thread_call_t,uint64_t){pending=true;}
static unsigned native_legacy_vblank_hz(){return panel;}
static bool tb710fu_backlight_is_off(){return off;}
static int tb710fu_panel_switch_hz(unsigned hz){panel=hz;calls++;return 0;}
static void PE_parse_boot_argn(const char*,unsigned*,unsigned){}
static thread_call_t thread_call_allocate_with_options(thread_call_t f,void*,int,int){return f;}
#include "Rate470.inc"
int main(){
 startRate470();
 auto tick=[](unsigned n){assert(pending); pending=false; rateFrames470=n; rateCall470(nullptr,nullptr);};
 for(int i=0;i<9;i++)tick(0);
 assert(panel==144);tick(0);assert(panel==120);
 off=true;tick(100);assert(panel==120);off=false;
 tick(15);assert(panel==144);
 for(int i=0;i<14;i++)tick(0);
 assert(panel==144);for(int i=0;i<5;i++)tick(0);
 assert(panel==120);tick(30);assert(panel==144 && calls==4);
 panel=60;tick(0);assert(!pending && calls==4);puts("OK");
}
