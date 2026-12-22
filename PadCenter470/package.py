"""Package the ad-hoc signed app and its separately installed, hash-pinned Mach service."""
from pathlib import Path
import json,sys,plistlib,tarfile,hashlib,struct,shutil,subprocess
root=Path(__file__).resolve().parent
tmp,out=map(Path,sys.argv[2:4])
app=tmp/'PadCenter470.app'
binary=app/'Contents/MacOS/PadCenter470'
label='local.unixnu470.padpower'
bundle='local.unixnu470.padcenter'
helper=tmp/'PadPower470'
def plist(file,obj):
    file.write_bytes(plistlib.dumps(obj))
    assert plistlib.loads(file.read_bytes())==obj
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def verify(file,ident):
    b=file.read_bytes()
    le=lambda i:struct.unpack_from('<I',b,i)[0]
    be=lambda i:struct.unpack_from('>I',b,i)[0]
    assert le(0)==0xfeedfacf and le(4)==0x100000c and le(8)==0 and le(12)==2
    j=32;signature=0;libs=[];mini=0
    for _ in range(le(16)):
        op=le(j)
        if op==0x1d:signature=le(j+8)
        if op==0x32:mini=le(j+12)
        if op in (0xc,0x80000018,0x8000001f):
            lib=b[j+le(j+8):j+le(j+4)].split(b'\0')[0].decode()
            assert lib.startswith(('/usr/lib/','/System/Library/')),lib
            libs.append(lib)
        j+=le(j+4)
    assert signature and be(signature)==0xfade0cc0 and mini==0xf0000
    slots={be(k):signature+be(k+4) for k in range(signature+12,signature+12+8*be(signature+8),8)}
    cd=slots[0]
    assert be(cd)==0xfade0c02 and be(cd+12)&2 and b[cd+36:cd+38]==bytes([32,2])
    # Ad-hoc files have no CMS identity. Check CodeDirectory and special slots directly.
    assert be(slots[65536])==0xfade0b01 and be(slots[65536]+4)==8
    assert be(signature+4)<=len(b)-signature
    raw=b[cd:cd+be(cd+4)]
    assert raw[be(cd+20):].split(b'\0')[0].decode()==ident
    offset=be(cd+16);limit=be(cd+32);page=1<<b[cd+39]
    assert limit==signature and (limit+page-1)//page==be(cd+28)
    assert offset+32*be(cd+28)==len(raw)
    for slot in range(1,be(cd+24)+1):
        value=raw[offset-slot*32:offset-slot*32+32]
        if slot in slots:
            start=slots[slot]
            assert value==hashlib.sha256(b[start:start+be(start+4)]).digest()
        elif file!=binary or slot not in (1,3):
            assert not any(value)
    for i in range(be(cd+28)):
        assert raw[offset+32*i:offset+32*i+32]==hashlib.sha256(b[i*page:min((i+1)*page,limit)]).digest()
    if file==binary:
        for slot,resource in [(1,app/'Contents/Info.plist'),(3,app/'Contents/_CodeSignature/CodeResources')]:
            assert raw[offset-slot*32:offset-slot*32+32].hex()==sha(resource)
        assert any('AppKit.framework' in lib for lib in libs)
    return dict(cdhash=hashlib.sha256(raw).hexdigest()[:40],sha256=sha(file),pages=be(cd+28),libraries=libs)
if sys.argv[1]=='info':
    plist(app/'Contents/Info.plist',dict(CFBundleName='PadCenter470',CFBundleDisplayName='小新控制中心',
        CFBundleExecutable='PadCenter470',CFBundleIdentifier=bundle,CFBundlePackageType='APPL',
        CFBundleShortVersionString='0.2.0',CFBundleVersion='2',CFBundleInfoDictionaryVersion='6.0',
        LSUIElement=True,LSMultipleInstancesProhibited=True,NSHighResolutionCapable=True,
        LSMinimumSystemVersion='15.0',NSPrincipalClass='NSApplication',CFBundleDevelopmentRegion='zh_CN'))
elif sys.argv[1]=='pin':
    key=verify(binary,bundle)['cdhash']
    req=f'identifier "{bundle}" and cdhash H"{key}"'
    (tmp/'ClientIdentity.h').write_text('static const char kClientRequirement[]='+json.dumps(req)+';\n')
    print('Client pin',key)
elif sys.argv[1] in ('verify','archive'):
    client=verify(binary,bundle);service=verify(helper,label)
    assert client['cdhash'].encode() in helper.read_bytes()
    assert client['cdhash'].encode() in (tmp/'ClientIdentity.h').read_bytes()
    print('Verified ad-hoc CodeDirectories and app resources. Pages:',client['pages'],service['pages'])
    if sys.argv[1]=='verify':raise SystemExit(0)
    plist(tmp/(label+'.plist'),dict(Label=label,ProgramArguments=['/Library/PrivilegedHelperTools/PadPower470'],
          MachServices={label:True},ThrottleInterval=10,ProcessType='Background'))
    for name in ['user.sh','service.sh','README.md','terminal-pattern.sh']:
        (tmp/name).write_bytes((root/name).read_bytes().replace(b'\r\n',b'\n'))
    files=[app,helper,tmp/(label+'.plist'),tmp/'user.sh',tmp/'service.sh',tmp/'README.md',tmp/'terminal-pattern.sh']
    upgrade=tmp/'upgrade.sh'
    upgrade.write_text((root/'upgrade.sh').read_text().replace('__CLIENT__',sha(binary)).replace('__SERVICE__',sha(helper)))
    subprocess.run(['bash','-n',upgrade],check=True)
    files.append(upgrade)
    digests={str(p.relative_to(tmp)):sha(p) for f in files for p in ([f] if f.is_file() else sorted(f.rglob('*'))) if p.is_file()}
    check=tmp/'SHA256SUMS'
    check.write_text(''.join(f'{v}  {k}\n' for k,v in digests.items()))
    archive=tmp/'PadCenter470-arm64.tar.gz'
    def normalize(t):
        t.uid=t.gid=0;t.uname=t.gname='';t.mtime=0
        t.mode=0o755 if t.isdir() or Path(t.name).name in ('PadCenter470','PadPower470','service.sh','user.sh') else 0o644
        return t
    with tarfile.open(archive,'w:gz',format=tarfile.USTAR_FORMAT) as tar:
        for f in files+[check]:
            tar.add(f,arcname='PadCenter470/'+f.name,filter=normalize)
    with tarfile.open(archive) as tar:
        for name,expected in digests.items():
            assert hashlib.sha256(tar.extractfile('PadCenter470/'+name).read()).hexdigest()==expected
        assert all(not t.issym() and not t.islnk() and '..' not in Path(t.name).parts for t in tar)
    report=dict(app=client,service=service,files=digests,archive_sha256=sha(archive),arch='arm64',minimum='15.0')
    shutil.copyfile(archive,out/archive.name)
    (out/'verification.json').write_text(json.dumps(report,indent=2)+'\n')
    print('Archive verified',archive.stat().st_size,sha(archive))
else:raise SystemExit('unknown stage')
