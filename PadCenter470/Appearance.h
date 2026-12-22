// Appearance and keycaps are separate from input delivery and power management.
static bool darkAppearance(NSView *v){
    return [[v.effectiveAppearance bestMatchFromAppearancesWithNames:
            @[NSAppearanceNameAqua,NSAppearanceNameDarkAqua]] isEqual:NSAppearanceNameDarkAqua];
}
static NSColor *paper(NSView *v, CGFloat light, CGFloat dark, CGFloat alpha=1){
    return [NSColor colorWithWhite:darkAppearance(v)?dark:light alpha:alpha];
}
static void roundFill(NSRect r,CGFloat radius,NSColor *color){
    [color setFill];
    [[NSBezierPath bezierPathWithRoundedRect:r xRadius:radius yRadius:radius] fill];
}
static void glyph(NSString *text,NSRect box,CGFloat pts,NSColor *fg,NSFontWeight weight){
    if(!text.length)return;
    NSDictionary *a;NSSize s;
    do{
        a=@{NSFontAttributeName:[NSFont systemFontOfSize:pts weight:weight],NSForegroundColorAttributeName:fg};
        s=[text sizeWithAttributes:a];pts-=.5;
    }while(s.width>box.size.width-4 && pts>9);
    [text drawAtPoint:NSMakePoint(round(NSMidX(box)-s.width*.5),round(NSMidY(box)-s.height*.5)) withAttributes:a];
}
static BOOL symbol(NSString *name,NSRect box,CGFloat size,NSColor *color){
    if(!name.length)return NO;
    NSImage *image=[NSImage imageWithSystemSymbolName:name accessibilityDescription:nil];
    if(!image)return NO;
    NSImageSymbolConfiguration *cfg=[NSImageSymbolConfiguration configurationWithPointSize:size weight:NSFontWeightMedium];
    cfg=[cfg configurationByApplyingConfiguration:[NSImageSymbolConfiguration configurationWithHierarchicalColor:color]];
    image=[image imageWithSymbolConfiguration:cfg];
    if(!image || !image.size.width || !image.size.height)return NO;
    CGFloat z=std::min({1.,box.size.width/image.size.width,box.size.height/image.size.height});
    CGFloat w=image.size.width*z,h=image.size.height*z;
    [image drawInRect:NSMakeRect(round(NSMidX(box)-w/2),round(NSMidY(box)-h/2),w,h)
             fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
    return YES;
}
@interface Surface:NSView
@property(nonatomic) BOOL module;
@end
@implementation Surface
- (BOOL)isFlipped{return YES;}
- (BOOL)acceptsFirstMouse:(NSEvent*)e{return YES;}
- (void)viewDidChangeEffectiveAppearance{[super viewDidChangeEffectiveAppearance];self.needsDisplay=YES;}
- (void)drawRect:(NSRect)r{
    if(_module)roundFill(self.bounds,17,paper(self,1,.22,.51));
}
@end
@interface Glass:NSPanel
@property(nonatomic,strong) Surface *body;
@end
@implementation Glass
- (BOOL)canBecomeKeyWindow{return NO;}
- (BOOL)canBecomeMainWindow{return NO;}
@end
enum ButtonKind{Action,Feature,Mode,Keycap};
@interface Tile:NSButton
@property(nonatomic) BOOL chosen,quiet;
@property(nonatomic) ButtonKind kind;
@property(nonatomic,copy) NSString *icon,*alternate;
@end
@implementation Tile
- (BOOL)acceptsFirstMouse:(NSEvent*)e{return YES;}
- (BOOL)acceptsFirstResponder{return NO;}
- (BOOL)needsPanelToBecomeKey{return NO;}
- (void)viewDidChangeEffectiveAppearance{[super viewDidChangeEffectiveAppearance];self.needsDisplay=YES;}
- (void)setChosen:(BOOL)v{
    if(_chosen!=v){_chosen=v;self.needsDisplay=YES;}
}
- (void)drawRect:(NSRect)rect{
    NSRect b=self.bounds;
    CGFloat w=b.size.width,h=b.size.height;
    NSColor *fg=self.enabled?NSColor.labelColor:NSColor.disabledControlTextColor;
    NSColor *accent=self.enabled?NSColor.controlAccentColor:NSColor.disabledControlTextColor;
    NSColor *fill=paper(self,1,.24,.58);
    if(_kind==Keycap){
        // Separate key face and bottom lip. No per-key backdrop or offscreen blur.
        NSRect face=NSMakeRect(0,self.highlighted?1.5:0,w,h-1.5);
        roundFill(NSMakeRect(0,1.5,w,h-1.5),9,paper(self,.18,.02,.30));
        fill=_quiet?paper(self,.82,.22,.96):paper(self,1,.36,.98);
        if(_chosen){fill=accent;fg=NSColor.whiteColor;}
        if(self.highlighted){fill=paper(self,.67,.58);fg=NSColor.labelColor;}
        roundFill(face,9,fill);
        if(symbol(_icon,face,18,fg))return;
        if(_alternate.length && w>=36 && h>=36){
            glyph(_alternate,NSMakeRect(2,NSMinY(face)+2,w-4,h*.36),12,NSColor.secondaryLabelColor,NSFontWeightMedium);
            face.origin.y+=h*.29;face.size.height-=h*.29;
        }
        glyph(self.title,face,self.font.pointSize,fg,_quiet?NSFontWeightMedium:NSFontWeightRegular);
        return;
    }
    if(_kind==Feature){
        roundFill(b,16,self.highlighted?paper(self,.8,.38,.84):fill);
        NSRect disk=NSMakeRect(11,(h-34)/2,34,34);
        roundFill(disk,17,_chosen?accent:[NSColor.labelColor colorWithAlphaComponent:.08]);
        symbol(_icon,disk,16,_chosen?NSColor.whiteColor:fg);
        glyph(self.title,NSMakeRect(49,0,w-54,h),14,fg,NSFontWeightMedium);
        if(_chosen)roundFill(NSMakeRect(w-13,8,5,5),2.5,accent);
        return;
    }
    if(_kind==Mode || _chosen){
        fill=_chosen?accent:(self.highlighted?paper(self,.78,.35,.65):NSColor.clearColor);
        if(_chosen)fg=NSColor.whiteColor;
    }else if(self.highlighted)fill=paper(self,.8,.35,.7);
    roundFill(b,_kind==Mode?12:h/2,fill);
    if(_kind==Mode){
        if(symbol(_icon,NSMakeRect(9,0,24,h),15,fg))b=NSMakeRect(30,0,w-35,h);
    }else if(symbol(_icon,b,13,fg))return;
    glyph(self.title,b,self.font.pointSize,fg,NSFontWeightMedium);
}
@end

static void module(NSView *parent,NSRect bounds){
    Surface *card=[[Surface alloc]initWithFrame:bounds];
    card.module=YES;[parent addSubview:card];
}
@protocol PadGlassHost
@property CGFloat cornerRadius;
@property(nonatomic,strong) NSView *contentView;
@end
static Glass *sheet(CGFloat w,CGFloat h){
    NSRect frame=NSMakeRect(0,0,w,h);
    Glass *p=[[Glass alloc] initWithContentRect:frame
        styleMask:NSWindowStyleMaskBorderless|NSWindowStyleMaskNonactivatingPanel
        backing:NSBackingStoreBuffered defer:NO];
    p.level=NSFloatingWindowLevel+3;p.hidesOnDeactivate=NO;p.releasedWhenClosed=NO;
    p.backgroundColor=NSColor.clearColor;p.opaque=NO;p.hasShadow=YES;
    p.collectionBehavior=NSWindowCollectionBehaviorCanJoinAllSpaces|NSWindowCollectionBehaviorFullScreenAuxiliary;
    Surface *v=[[Surface alloc] initWithFrame:frame];
    v.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    p.body=v;
    Class cls=NSClassFromString(@"NSGlassEffectView");
    if([cls isSubclassOfClass:NSView.class] && [cls instancesRespondToSelector:@selector(setContentView:)]
            && [cls instancesRespondToSelector:@selector(setCornerRadius:)]){
        NSView<PadGlassHost> *glass=(NSView<PadGlassHost>*)[[cls alloc]initWithFrame:frame];
        glass.cornerRadius=23;glass.contentView=v;p.contentView=glass;
    }else{
        NSVisualEffectView *mat=[[NSVisualEffectView alloc]initWithFrame:frame];
        mat.material=NSVisualEffectMaterialPopover;
        mat.blendingMode=NSVisualEffectBlendingModeBehindWindow;
        mat.state=NSVisualEffectStateActive;
        mat.wantsLayer=YES;mat.layer.cornerRadius=20;mat.layer.masksToBounds=YES;
        [mat addSubview:v];p.contentView=mat;
    }
    return p;
}
static NSTextField *caption(NSView *v,NSString *s,NSRect r,CGFloat size,BOOL strong=NO){
    NSTextField *l=[NSTextField labelWithString:s];
    l.frame=r;l.font=[NSFont systemFontOfSize:size weight:strong?NSFontWeightSemibold:NSFontWeightRegular];
    l.textColor=strong?NSColor.labelColor:NSColor.secondaryLabelColor;
    l.maximumNumberOfLines=1;l.lineBreakMode=NSLineBreakByTruncatingTail;
    [v addSubview:l];return l;
}
static Tile *tile(NSView *parent,NSRect r,NSString *t,id target,SEL sel,int tag,CGFloat size=15,
                  ButtonKind kind=Action,NSString *symbolName=nil){
    Tile *b=[[Tile alloc]initWithFrame:r];b.bordered=NO;b.title=t;b.font=[NSFont systemFontOfSize:size];
    b.tag=tag;b.target=target;b.action=sel;b.focusRingType=NSFocusRingTypeNone;
    b.kind=kind;b.icon=symbolName;
    [parent addSubview:b];return b;
}
static NSString *keyIcon(int code,bool on){
    switch(code){
        case Shift:return on?@"shift.fill":@"shift";
        case Option:return @"option";
        case Cmd:return @"command";
        case Hide:return @"keyboard.chevron.compact.down";
        case 40:return @"return";
        case 42:return @"delete.left";
        case 43:return @"arrow.right.to.line";
        case 79:return @"arrow.right";
        case 80:return @"arrow.left";
        case 81:return @"arrow.down";
        case 82:return @"arrow.up";
        default:return nil;
    }
}
