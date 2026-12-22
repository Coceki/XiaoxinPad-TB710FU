# Production subset of gfxshadow P8. No new file I/O, diagnostic counters or settings.
assert name=='gfxws'
marker='static BOOL nm_v2_use_realtime_executors(void) {'
replace(marker,'''// Keep the direct import path for all other applications, including WindowServer.
static inline bool nm470_terminal_shadow(void) {
    static const bool active=[] {
        const char *p=getprogname();
        return p && strcmp(p,"Terminal")==0;
    }();
    return active;
}

'''+marker)
a='    BOOL p0NeedsShadow = nm_v2_plane_needs_shadow((uint64_t)bpr, planeOffsetFromPage);'
replace(a,a+'''
    // Terminal's BGRA window backing is also updated by the CPU between Metal passes.
    // Use #510 to preserve unmodified rows including short last rows. All regular
    // format, span, lock, alias, submission and fence validation still applies.
    if (nm470_terminal_shadow() && planeCount==0 && plane==0 && !bindBiPlanarYCbCr &&
        (fmt==NM_FMT_BGRA8_UNORM || fmt==NM_FMT_BGRA8_UNORM_SRGB) &&
        (surfFourCC==0x42475241u || surfFourCC==0u) &&
        desc.width==IOSurfaceGetWidth(iosurface) && desc.height==IOSurfaceGetHeight(iosurface) &&
        desc.width>=64 && desc.height>=32 && bpr>=4ULL*desc.width && bpr<=4ULL*desc.width+255u &&
        planeHeight==desc.height && planeBytes<=64ULL*1024*1024) {
        p0NeedsShadow=YES;
    }''')
a='            needsUpload = !r->_shadowHasValidData || (curSeed != r->_lastSyncedSeed) || hasDirectAlias;'
replace(a,a+'''
            // An unchanged IOSurface seed alone need not imply unchanged backing data.
            if (nm470_terminal_shadow()) needsUpload=YES;''')
assert 'NM470_CASE' not in s and 'Term470::' not in s and 'Pad470x' not in s
# The selection conditions must be identical to the tested P8 source.
tested=(proj/'artifacts/start470/gfxshadow/gfxshadow.patch').read_text()
for k in ['(fmt==NM_FMT_BGRA8_UNORM || fmt==NM_FMT_BGRA8_UNORM_SRGB) &&',
          '(surfFourCC==0x42475241u || surfFourCC==0u) &&',
          'desc.width==IOSurfaceGetWidth(iosurface) && desc.height==IOSurfaceGetHeight(iosurface) &&',
          'desc.width>=64 && desc.height>=32 && bpr>=4ULL*desc.width && bpr<=4ULL*desc.width+255u &&',
          'planeHeight==desc.height && planeBytes<=64ULL*1024*1024)']:
    assert k in s and k in tested

# limingerf/UniXNU-tb710fu@58abced63c1b03c2fe5bbbafe2eabfa22ed2621d
# 0042 adapted to 24d15979 (both texture declarations already __unsafe_unretained).
stable=(proj/'artifacts/start470/gfxstable/gfxstable.patch').read_bytes()
assert sha(stable)=='e8bc28c98c58893c4c2e041ae451e57141250ff76a0f14c3af4529c1aa9f306b'
assert s==(root/'gfxstable/work/PadNativeMetal'/path).read_text()
p,=(proj/'artifacts/start470/perf-stable/pl287').glob('0042-*.patch')
assert sha(p.read_bytes())=='48324ee245bf9130615b662033b4009e97a5f38a63dbaa118f8293118ff549e2'
hunk=p.read_text().split('@@\n')[-1].splitlines(keepends=True)
assert sum(l.startswith('+') for l in hunk)==19 and all(l.startswith((' ','+')) for l in hunk)
def adapt(lines):
    t=''.join(l[1:] for l in lines)
    return t.replace('write(NMV2Texture *tex)', 'write(__unsafe_unretained NMV2Texture *tex)').replace('    NMV2Texture *base = tex;', '    __unsafe_unretained NMV2Texture *base = tex;')
prior=s
replace(adapt([l for l in hunk if l[0]==' ']),adapt(hunk))
assert s.replace(adapt(hunk),adapt([l for l in hunk if l[0]==' ']))==prior
assert all(x in s for x in ['gNmWsFinishHooked','gNmWsInExternalUpdate','gNmWsExternalUpdateStartNs','NATIVE_METAL_FORCE_WS_SCANOUT_SYNC'])
(out/'from-gfxstable.patch').write_text(''.join(difflib.unified_diff(prior.splitlines(True),s.splitlines(True),'a/'+path,'b/'+path)))
