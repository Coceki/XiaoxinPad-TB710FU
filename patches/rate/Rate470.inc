// Single sleepable callback, outside the display lock and interrupt path.
static thread_call_t rateCall470;
static uint32_t rateFrames470;
static void schedule470(unsigned ms) {
    uint64_t deadline;
    clock_interval_to_deadline(ms, 1000000u, &deadline);
    thread_call_enter_delayed(rateCall470,deadline);
}
static void runRate470(thread_call_param_t,thread_call_param_t) {
    static unsigned quiet=0, cooldown=0, expected=144;
    const unsigned frames=__atomic_exchange_n(&rateFrames470,0u,__ATOMIC_RELAXED);
    unsigned hz=native_legacy_vblank_hz();
    if (!gVblankActive || tb710fu_backlight_is_off() ||
        !__atomic_load_n(&gBlankDesired,__ATOMIC_ACQUIRE)) {
        quiet=0; cooldown=6;
        schedule470(1500); return;
    }
    if (hz!=expected) {
        printf("Rate470 external mode=%u expected=%u stopped\n",hz,expected);
        return;
    }
    if(cooldown) --cooldown;
    quiet=(!cooldown && hz==144 && frames<=4)?quiet+1:0;
    unsigned next=quiet>=10?120:((hz==120 && frames>=10)?144:hz);
    if(next!=hz){
        int rc=tb710fu_panel_switch_hz(next);
        printf("Rate470 %u->%u frames=%u rc=%d\n",hz,next,frames,rc);
        if(rc || native_legacy_vblank_hz()!=next) return;
        expected=next; quiet=0; cooldown=8;
    }
    schedule470(500);
}
static void startRate470(void) {
    unsigned enabled=1;
    PE_parse_boot_argn("rate470",&enabled,sizeof(enabled));
    if(!enabled || rateCall470) return;
    rateCall470=thread_call_allocate_with_options(runRate470,nullptr,
          THREAD_CALL_PRIORITY_KERNEL,THREAD_CALL_OPTIONS_ONCE);
    if(rateCall470){printf("Rate470 armed\n");schedule470(20000);}
}
