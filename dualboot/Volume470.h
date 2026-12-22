/* A complete RAM-volume comparison. This supplies corroboration, never a
 * trusted slot. Called only on DarwinBoot's already located initrd handle. */
#ifndef TB470_VOLUME_H
#define TB470_VOLUME_H
static inline int tb470_volume(EFI_BLOCK_IO_PROTOCOL *io,const UINT8 *memory,UINT64 count) {
    if (!io || !io->ReadBlocks || !io->Media || !memory || count<512 ||
        count>134217728ULL || (UINTN)memory>MAX_UINTN-count) return 0;
    EFI_BLOCK_IO_MEDIA *media=io->Media;
    UINT32 id=media->MediaId;
    UINT64 limit=(count+511)&~511ULL;
    UINT8 *scratch=(UINT8 *)AllocatePool(4096);
    if(!scratch)return 0;
    int ok=0;
    for(UINT64 off=0;off<limit;) {
        if(io->Media!=media || media->MediaId!=id || !media->MediaPresent ||
           media->LogicalPartition || media->RemovableMedia || !media->ReadOnly ||
           media->WriteCaching || media->LastBlock!=limit/512-1 || media->BlockSize!=512 ||
           (media->IoAlign>1 && (media->IoAlign>4096 || (media->IoAlign&(media->IoAlign-1)) ||
           ((UINTN)scratch & (media->IoAlign-1)))))goto done;
        UINTN n=(UINTN)((limit-off)<4096?limit-off:4096);
        UINTN real=(UINTN)(count-off<n?count-off:n);
        if(EFI_ERROR(io->ReadBlocks(io,id,off/512,n,scratch)) ||
           io->Media!=media || media->MediaId!=id || !media->MediaPresent ||
           !media->ReadOnly || media->WriteCaching || media->LogicalPartition || media->RemovableMedia ||
           media->BlockSize!=512 || media->LastBlock!=limit/512-1 ||
           CompareMem(scratch,memory+off,real)!=0)goto done;
        off+=n;
    }
    ok=1;
done:
    FreePool(scratch);
    return ok;
}
#endif
