#pragma once
#include "Resolver.h"
#include "DialogueSignatures.h"
#include "New3663Signatures.h"
#include "New3850Signatures.h"
namespace crimson {
// These prologues contain no RIP-relative instructions. Each trampoline copies
// complete instructions and has its own unwind description; the native body keeps its
// original exception/unwind metadata.
static const U8 DialogueInputTrampolineUnwind[16] =
    {1,15,6,0,15,0x34,8,0,15,0xC0,13,0x70,12,0x60,11,0x50};
static const U8 DialogueUpdateTrampolineUnwind[16] =
    {1,15,6,0,15,0x74,4,0,15,0x64,3,0,15,0x34,2,0};
// The refactored update's copied entry moves no stack pointer or nonvolatile
// register before byte 15. Windows therefore needs a zero-operation UNWIND_INFO.
// The refactored native input's first 15 bytes save RBX at [entry RSP+0x20],
// then push RBP, RSI, RDI, R12. At the continuation SP has moved 0x20, so
// RBX resides at [current RSP+0x40], encoded as 8 scaled stack slots.
// RBX is not modified in either copied entry. Defer SAVE_NONVOL until the
// complete copied frame exists; partial-prologue unwinds recover completed
// pushes while retaining the still-live caller RBX. SAVE codes precede PUSHes.
static const U8 NewInputTrampolineUnwind[16] =
    {1,15,6,0,15,0x34,8,0,15,0xC0,13,0x70,12,0x60,11,0x50};
static const U8 NewUpdateTrampolineUnwind[16] = {1,0,0,0};
// 3663 removed an argument-home store. Copy through the complete R12 push
// (16 bytes), not half of that instruction. RBX is at entry-RSP+0x10;
// after four pushes this is current-RSP+0x30, or six unwind stack slots.
static const U8 PatchUpdateTrampolineUnwind[16] =
    {1,16,6,0,16,0x34,6,0,16,0xC0,14,0x70,13,0x60,12,0x50};
struct DialogueResolved {
    U32 input=0,update=0,advance=0,current=0,finish=0,database=0;
    U32 symbols[DialogueSymbolCount]{};
    const char* failure="dialogue resolver not run";
    bool ready=false,inputReady=false;
    U32 inputSkip=0,inputHelper=0;
    U8 cacheLayout=0,updateLength=15;
    U32 ruleRowsOffset=0x120;
    const U8*updateEntry=nullptr;
    const U8*updateUnwind=nullptr;
};
inline bool executableRange(const Image& im,U32 r,U32 n=1) {
    return im.code(r,n);
}
inline bool dialogueUnwind(const Image&im,U32 r,const DialoguePattern&p) {
    U32 lo=0,hi=im.exceptionSize/12;
    while(lo<hi){U32 m=lo+(hi-lo)/2;const U8*e=im.base+im.exceptionRva+12*m;if(u32(e)<r)lo=m+1;else hi=m;}
    if(lo==im.exceptionSize/12)return false;
    const U8*e=im.base+im.exceptionRva+lo*12;U32 uw=u32(e+8);
    return u32(e)==r&&u32(e+4)==r+p.shape.size&&im.accessible(uw,p.unwindSize)&&same(im.base+uw,p.unwind,p.unwindSize);
}
inline bool dialogueReferences(const Image&im,U32 r,const DialoguePattern&p,DialogueResolved&z) {
    for(U32 i=0;i<p.refCount;++i){const auto&q=p.refs[i];U32 target=relative(im,r,q.displacement,q.next);
        if(!target||!im.range(target,8)||(q.executable&&!executableRange(im,target,5)))return false;
        U32&v=z.symbols[q.symbol];if(v&&v!=target)return false;v=target;}
    return dialogueUnwind(im,r,p);
}

// The 3663 rule cache getter uses three contiguous unwind fragments. Verify
// their chain-to-parent records rather than assuming every native function has
// exactly one RUNTIME_FUNCTION entry.
inline bool validateCacheGetter3663(const Image&im,U32 r){
    const U8 first[]={1,4,1,0,4,0x42,0,0};
    const U8 second[]={0x21,5,2,0,5,0x34,4,0};
    const U8 third[]={0x21,0,2,0,0,0x34,4,0};
    if(!im.code(r,PatchDatabaseSignature.size)||!masked(im.base+r,PatchDatabaseSignature)||
       !newUnwind(im,r,0x2E,first,8))return false;
    const U8*parent=runtimeOwner(im,r,0x2E);if(!parent)return false;
    const U32 offsets[]={0x2E,0x59},sizes[]={0x2B,0x1C};
    const U8*unwinds[]={second,third};
    for(U32 i=0;i<2;++i){
        const U8*e=runtimeOwner(im,r+offsets[i],sizes[i]);
        if(!e||u32(e)!=r+offsets[i]||u32(e+4)!=r+offsets[i]+sizes[i])return false;
        U32 uw=u32(e+8);
        if(!im.accessible(uw,20)||!same(im.base+uw,unwinds[i],8)||!same(im.base+uw+8,parent,12))return false;
    }
    // The fallback database must agree at all three native return sites.
    U32 fallback=relative(im,r,0x17,0x1B);
    return fallback&&im.accessible(fallback,8)&&relative(im,r,0x4B,0x4F)==fallback&&
        relative(im,r,0x60,0x64)==fallback;
}

// Resolve native dependencies through the verified owning call graph. A
// duplicated generic helper elsewhere is not a reason to reject its exact,
// independently referenced target. Function boundaries and unwind still match.
inline bool linkedShape(const Image&im,U32 r,const Signature&s){
    return r&&im.code(r,s.size)&&im.accessible(r,s.size)&&masked(im.base+r,s);
}
// The owned update hook is still checked in full. Only the record-vector
// displacement and two exactly equivalent scale-one base/index encodings may
// move. REX.X/REX.B are checked as part of each complete equivalent instruction.
inline U32 adaptiveDialogueUpdate(const Image&im){
    U8 mask[sizeof(LatestUpdateMask)];copy(mask,LatestUpdateMask,sizeof(mask));
    const U32 rowFields[]={0x278u,0x2F6u,0x8D9u};
    for(U32 off:rowFields)for(U32 i=0;i<4;++i)mask[off+i]=0;
    mask[0x2EB]=mask[0x8CB]=mask[0x8CE]=0;
    const Signature signature={LatestUpdateBytes,mask,sizeof(mask),nullptr,0};
    U32 r=unique(im,signature);if(!r)return 0;
    const U8 a[]={0x43,0x8B,0x04,0x27},b[]={0x43,0x8B,0x04,0x3C};
    const U8 c[]={0x42,0x8B,0x04,0x27},d[]={0x41,0x8B,0x04,0x3C};
    return (same(im.base+r+0x2E8,a,4)||same(im.base+r+0x2E8,b,4))&&
           (same(im.base+r+0x8CB,c,4)||same(im.base+r+0x8CB,d,4))?r:0;
}
// Native dependencies are reached only from a completely verified caller. They
// are not hooked: their internal dialogue/quest implementation remains native.
// Require their incoming ABI, frame description and complete matching epilogue,
// but do not confuse a native body insertion with a changed callable contract.
inline bool dialogueDependencyExtent(const Image&im,U32 r,U32 minimum,const U8*unwind,U32 unwindSize,
                                     const U8*epilogue,U32 epilogueSize,U32&length){
    const U8*owner=r?runtimeOwner(im,r,minimum):nullptr;
    if(!owner||u32(owner)!=r)return false;
    length=u32(owner+4)-r;
    return length>=minimum+epilogueSize&&length<=65536&&im.code(r,length)&&im.accessible(r,length)&&
        same(im.base+r+length-epilogueSize,epilogue,epilogueSize)&&
        newUnwind(im,r,length,unwind,unwindSize);
}
inline bool dialogueCacheReadShape(const U8*p){
    // MOV RCX,[store]; CALL getter; MOV result,[fallback]; TEST RAX;
    // CMOVNE result,RAX. The returned register must agree in MOV and CMOVNE.
    const U8 lead[]={0x48,0x8B,0x0D},test[]={0x48,0x85,0xC0};
    bool reg=(p[12]==0x48&&(p[14]==0x0D||p[14]==0x15))||
        (p[12]==0x4C&&(p[14]==0x05||p[14]==0x0D||p[14]==0x15));
    return same(p,lead,3)&&p[7]==0xE8&&reg&&p[13]==0x8B&&same(p+19,test,3)&&
        p[22]==p[12]&&p[23]==0x0F&&p[24]==0x45&&p[25]==(0xC0|(p[14]&0x38));
}
inline bool dialogueCacheReads(const Image&im,U32 r,U32 length,U32 getter,U32 store,U32 fallback,U32 minimum){
    if(length<26||!im.code(r,length)||!im.accessible(r,length))return false;
    U32 count=0;
    for(U32 off=0;off<=length-26;++off){
        const U8*p=im.base+r+off;
        if(!dialogueCacheReadShape(p))continue;
        U32 a=relative(im,r+off,8,12),b=relative(im,r+off,3,7),c=relative(im,r+off,15,19);
        // Other native caches are unrelated. A partially agreeing reference
        // cannot silently switch the dialogue getter, store or default record.
        if(a!=getter&&b!=store&&c!=fallback)continue;
        if(a!=getter||b!=store||c!=fallback||++count>64)return false;
    }
    // Every call to this getter needs the complete checked cache-read sequence;
    // scanning a bounded native extent cannot approve a new calling convention.
    for(U32 off=0;off<=length-5;++off)if(im.base[r+off]==0xE8&&relative(im,r+off,1,5)==getter){
        if(off<7||off>length-19||!dialogueCacheReadShape(im.base+r+off-7))return false;
    }
    return count>=minimum;
}
inline U32 dialogueUniqueBlock(const Image&im,U32 r,U32 length,const U8*bytes,const U8*mask,U32 size){
    if(!size||size>length||!im.code(r,length)||!im.accessible(r,length))return 0;
    const Signature pattern={bytes,mask,size,nullptr,0};U32 found=0;
    for(U32 off=0;off<=length-size;++off)if(masked(im.base+r+off,pattern)){
        if(found)return 0;found=r+off;}
    return found;
}
inline bool dialogueConsumedFields(const Image&im,U32 advance,U32 advanceLength,U32 finish,U32 finishLength,bool alternate){
    // These complete native fragments prove fields the mod actually reads.
    // Their locations may move as the native body gains new bookkeeping.
    // Context history: pointer +0x68, count +0x70, capacity +0x74; stride 24.
    if(!dialogueUniqueBlock(im,advance,advanceLength,LatestAdvanceBytes+0xEE,LatestAdvanceMask+0xEE,0x42)||
       !dialogueUniqueBlock(im,advance,advanceLength,LatestAdvanceBytes+0x11C7,LatestAdvanceMask+0x11C7,16))return false;
    // Finish's completion flag belongs to the same context register established
    // by its verified entry. Other native-only fields (including +0x78) stay
    // owned by the game; this mod neither emulates nor resets them.
    U8 completed[]={0xC6,0x46,0x3D,1,0x66,0xC7,0x46,0x3F,0,0};
    U8 completeMask[sizeof(completed)];for(U32 i=0;i<sizeof(completed);++i)completeMask[i]=255;
    if(alternate)completed[1]=completed[6]=0x43;
    if(!dialogueUniqueBlock(im,finish,finishLength,completed,completeMask,sizeof(completed)))return false;
    // Both native choice paths inspect the same record kind byte (+2), accepting
    // 0/1. Check the exact comparison opcodes and bounded branch destinations.
    U8 kindMask[22];for(U32 i=0;i<sizeof(kindMask);++i)kindMask[i]=255;
    for(U32 i=9;i<13;++i)kindMask[i]=0;for(U32 i=18;i<22;++i)kindMask[i]=0;
    const Signature kind={LatestAdvanceBytes+0x348,kindMask,sizeof(kindMask),nullptr,0};
    U32 count=0;
    for(U32 off=0;off<=advanceLength-kind.size;++off)if(masked(im.base+advance+off,kind)){
        U32 a=relative(im,advance+off,9,13),b=relative(im,advance+off,18,22);
        if(a<advance||a>=advance+advanceLength||b<advance||b>=advance+advanceLength||++count>8)return false;
    }
    return count>=2;
}
// A compact, independent native reader bounds the same database index before
// using it with stride 0x90. This verifies that the vector count still follows
// its pointer by eight bytes; a moved pointer alone cannot license stale reads.
// It is inspected only, never called/hooked. Unrelated copies are ignored.
inline bool dialogueRowCountWitness(const Image&im,U32 getter,U32 store,U32 fallback,U32 rows){
    static const U8 bytes[]={
        0x8B,0xD5,0x48,0x8B,0x0D,0x00,0x00,0x00,0x00,0xE8,0x00,0x00,0x00,0x00,0x48,0x8B,
        0x0D,0x00,0x00,0x00,0x00,0x48,0x85,0xC0,0x48,0x0F,0x45,0xC8,0x8B,0x43,0x2C,0x39,
        0x81,0x00,0x00,0x00,0x00,0x0F,0x86,0x00,0x00,0x00,0x00,0x8B,0xD5,0x48,0x8B,0x0D,
        0x00,0x00,0x00,0x00,0xE8,0x00,0x00,0x00,0x00,0x48,0x8B,0x15,0x00,0x00,0x00,0x00,
        0x48,0x85,0xC0,0x48,0x0F,0x45,0xD0,0x44,0x8B,0x4B,0x2C,0x4B,0x8D,0x0C,0xC9,0x48,
        0xC1,0xE1,0x04,0x48,0x8B,0x92,0x00,0x00,0x00,0x00,0x48,0x03,0xD1,0x44,0x8B,0x42,
        0x70,
    };
    static const U8 mask[]={
        0xFF,0xFF,0xFF,0xFF,0xFF,0x00,0x00,0x00,0x00,0xFF,0x00,0x00,0x00,0x00,0xFF,0xFF,
        0xFF,0x00,0x00,0x00,0x00,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
        0xFF,0x00,0x00,0x00,0x00,0xFF,0xFF,0x00,0x00,0x00,0x00,0xFF,0xFF,0xFF,0xFF,0xFF,
        0x00,0x00,0x00,0x00,0xFF,0x00,0x00,0x00,0x00,0xFF,0xFF,0xFF,0x00,0x00,0x00,0x00,
        0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
        0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0x00,0x00,0x00,0x00,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
        0xFF,
    };
    const Signature head={bytes,mask,37,nullptr,0},tail={bytes+43,mask+43,sizeof(bytes)-43,nullptr,0};
    const U32 minimum=head.size+2+tail.size;U32 witnesses=0;
    for(U32 si=0;si<im.sectionCount;++si){const auto&section=im.sections[si];
        if(!section.executable()||section.size<minimum||!im.accessible(section.rva,section.size))continue;
        for(U32 off=0;off<=section.size-minimum;++off){U32 r=section.rva+off;const U8*p=im.base+r;
            if(p[0]!=0x8B||p[1]!=0xD5||p[2]!=0x48||!masked(p,head))continue;
            // The same unsigned bounds branch may use short or near encoding
            // when the native cleanup block moves across the rel8 boundary.
            U32 branch=p[37]==0x76?2:p[37]==0x0F&&p[38]==0x86?6:0;
            U32 suffix=head.size+branch,extent=suffix+tail.size;
            if(!branch||extent>section.size-off||!masked(p+suffix,tail))continue;
            U32 firstStore=relative(im,r,5,9),firstDefault=relative(im,r,17,21);
            U32 secondStore=relative(im,r+suffix,5,9),secondDefault=relative(im,r+suffix,17,21);
            if(firstStore!=store&&secondStore!=store&&firstDefault!=fallback&&secondDefault!=fallback)continue;
            if(firstStore!=store||secondStore!=store||firstDefault!=fallback||secondDefault!=fallback||
               relative(im,r,10,14)!=getter||relative(im,r+suffix,10,14)!=getter||
               u32(p+33)!=rows+8||u32(p+suffix+43)!=rows)return false;
            const U8*owner=runtimeOwner(im,r,extent);
            if(!owner||u32(owner+4)-u32(owner)>65536)return false;
            I64 exit=branch==2?I64(r)+39+(signed char)p[38]:relative(im,r,39,43);
            U32 begin=u32(owner),end=u32(owner+4);
            if(exit<I64(r)+extent||exit>=end||!im.code(begin,end-begin)||!im.accessible(begin,end-begin)||
               !im.accessible(u32(owner+8),4)||++witnesses>64)return false;
        }
    }
    return witnesses!=0;
}
inline bool resolveDialogue3850(const Image&im,const Resolved&core,DialogueResolved&z,U32 update){
    z.cacheLayout=2;z.update=update;z.updateEntry=LatestUpdateBytes;
    z.updateLength=15;z.updateUnwind=NewUpdateTrampolineUnwind;
    z.current=relative(im,update,0xA7,0xAB);
    z.advance=relative(im,update,0x11D,0x121);
    z.finish=relative(im,update,0x148,0x14C);
    U8 currentMask[sizeof(LatestCurrentMask)];copy(currentMask,LatestCurrentMask,sizeof(currentMask));
    for(U32 i=0;i<4;++i)currentMask[0x39+i]=0;
    const Signature current={LatestCurrentBytes,currentMask,sizeof(currentMask),nullptr,0};
    if(!linkedShape(im,z.current,current)||!newCall(im,update,0x12E,z.current)||
       !newCall(im,update,0x11C,z.advance)||!newCall(im,update,0x147,z.finish)||
       !newCall(im,update,0x1FE,z.finish)){
        z.failure="linked interaction update/current/advance/finish contract mismatch";return false;
    }
    U32 advanceLength=0,finishLength=0;
    if(!dialogueDependencyExtent(im,z.advance,0x72,LatestAdvanceUnwind,sizeof(LatestAdvanceUnwind),
            LatestAdvanceBytes+sizeof(LatestAdvanceBytes)-20,20,advanceLength)||
       !dialogueDependencyExtent(im,z.finish,0x53,LatestFinishUnwind,sizeof(LatestFinishUnwind),
            LatestFinishBytes+sizeof(LatestFinishBytes)-27,27,finishLength)){
        z.failure="native dialogue dependency boundary, ABI frame or epilogue changed";return false;
    }
    U8 advanceMask[0x72];copy(advanceMask,LatestAdvanceMask,sizeof(advanceMask));
    for(U32 i=0;i<4;++i)advanceMask[0x5C+i]=0;
    const Signature advance={LatestAdvanceBytes,advanceMask,sizeof(advanceMask),nullptr,0};
    // Both reviewed register allocations preserve RCX=context, RDX=actor,
    // R8=player and R9B=completion. The mod never calls Finish directly.
    static const U8 alternateFinishEntry[]={
        0x48,0x89,0x5C,0x24,0x10,0x55,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57,
        0x48,0x81,0xEC,0x50,0x01,0x00,0x00,0x41,0x0F,0xB6,0xF9,0x49,0x8B,0xE8,0x4C,0x8B,
        0xEA,0x48,0x8B,0xD9,0x8B,0x51,0x04,0x48,0x8B,0x0D,0x00,0x00,0x00,0x00,0xE8,0x00,
        0x00,0x00,0x00,0x48,0x8B,0x0D,0x00,0x00,0x00,0x00,0x48,0x85,0xC0,0x48,0x0F,0x45,
        0xC8,0x8B,0x43,0x08,0x4C,0x8D,0x3C,0xC0,0x49,0xC1,0xE7,0x04,0x4C,0x03,0xB9,0x18,
        0x01,0x00,0x00,
    };
    U8 finishMask[0x53];copy(finishMask,LatestFinishMask,sizeof(finishMask));
    for(U32 i=0;i<4;++i)finishMask[0x4F+i]=0;
    const Signature finishA={LatestFinishBytes,finishMask,sizeof(finishMask),nullptr,0};
    const Signature finishB={alternateFinishEntry,finishMask,sizeof(finishMask),nullptr,0};
    bool finishOriginal=linkedShape(im,z.finish,finishA),finishAlternate=linkedShape(im,z.finish,finishB);
    if(!linkedShape(im,z.advance,advance)||!newCall(im,z.advance,0x67,z.current)||
       finishOriginal==finishAlternate||
       !dialogueConsumedFields(im,z.advance,advanceLength,z.finish,finishLength,finishAlternate)){
        z.failure="native dialogue dependency argument, row or current-node entry changed";return false;
    }
    U32 rows=u32(im.base+z.current+0x39);
    if(rows<0x80||rows>0x400||(rows&7)||u32(im.base+update+0x278)!=rows||
       u32(im.base+update+0x2F6)!=rows||u32(im.base+update+0x8D9)!=rows||
       u32(im.base+z.advance+0x5C)!=rows||u32(im.base+z.finish+0x4F)!=rows){
        z.failure="native dialogue record-vector layout disagrees";return false;
    }
    z.ruleRowsOffset=rows;
    z.database=relative(im,z.current,0x14,0x18);
    U32 store=relative(im,z.current,0xF,0x13),fallback=relative(im,z.current,0x1B,0x1F);
    if(!linkedShape(im,z.database,LatestDatabaseSignature)||!store||!fallback||
       !im.accessible(store,8)||!im.accessible(fallback,8)||
       !dialogueCacheReads(im,update,LatestUpdateSignature.size,z.database,store,fallback,4)||
       !dialogueCacheReads(im,z.current,LatestCurrentSignature.size,z.database,store,fallback,1)||
       !dialogueCacheReads(im,z.advance,advanceLength,z.database,store,fallback,3)||
       !dialogueCacheReads(im,z.finish,finishLength,z.database,store,fallback,2)||
       !dialogueRowCountWitness(im,z.database,store,fallback,rows)){
        z.failure="linked cache getter, store or default database references disagree";return false;
    }
    if(!newUnwind(im,update,LatestUpdateSignature.size,LatestUpdateUnwind,sizeof(LatestUpdateUnwind))||
       !newUnwind(im,z.current,LatestCurrentSignature.size,LatestCurrentUnwind,sizeof(LatestCurrentUnwind))||
       !newUnwind(im,z.database,LatestDatabaseSignature.size,LatestDatabaseUnwind,sizeof(LatestDatabaseUnwind))){
        z.failure="interaction hook/current/cache function boundary or unwind changed";return false;
    }
    U32 world=relative(im,update,0x60,0x64),stop=relative(im,update,0x87,0x8B);
    U32 invalidKey=relative(im,update,0x94,0x98),finished=relative(im,update,0x14E,0x152);
    if(!world||!invalidKey||!finished||!im.accessible(world,8)||!im.accessible(invalidKey,4)||!im.accessible(finished,4)||
       !im.code(stop,5)||im.base[stop]!=0xE9||!im.code(relative(im,stop,1,5),16)){
        z.failure="interaction data globals or voice-stop thunk changed";return false;
    }
    z.symbols[DialogueSymWorld]=world;z.symbols[DialogueSymGame]=core.symbols[Sym_GameManager];
    z.symbols[DialogueSymRuleStore]=store;z.symbols[DialogueSymStopVoice]=stop;
    z.symbols[DialogueSymInvalidVoiceKey]=invalidKey;z.symbols[DialogueSymFinishedResult]=finished;
    z.symbols[DialogueSymDatabase]=z.database;z.symbols[DialogueSymAdvance]=z.advance;
    z.symbols[DialogueSymCurrent]=z.current;z.symbols[DialogueSymFinish]=z.finish;
    z.ready=true;z.failure=nullptr;return true;
}

inline bool resolveDialogue3479(const Image&im,const Resolved&core,DialogueResolved&z){
    z=DialogueResolved{};z.ruleRowsOffset=0x110;
    if(core.profile!=1){z.failure="updated dialogue profile not active";return false;}
    z.input=core.nativeInput;z.inputSkip=core.skipSemantic;z.inputHelper=core.skipHelper;
    z.inputReady=validateSharedInput(im,core);
    if(!z.inputReady){z.failure="shared input event guards or hook ABI changed; cutscene route retained";return false;}
    U32 legacyUpdate=unique(im,NewUpdateSignature),patchUpdate=unique(im,PatchUpdateSignature);
    U32 latestUpdate=adaptiveDialogueUpdate(im);
    if((legacyUpdate!=0)+(patchUpdate!=0)+(latestUpdate!=0)!=1){
        z.failure="interaction update absent or ambiguous; independent routes retained";return false;
    }
    if(latestUpdate)return resolveDialogue3850(im,core,z,latestUpdate);
    const bool patch=patchUpdate!=0;
    z.cacheLayout=patch?1:0;z.update=patch?patchUpdate:legacyUpdate;
    z.updateEntry=patch?PatchUpdateBytes:NewUpdateBytes;
    z.updateUnwind=patch?PatchUpdateTrampolineUnwind:NewUpdateTrampolineUnwind;
    z.updateLength=patch?16:15;
    z.advance=relative(im,z.update,patch?0x118:0x11D,patch?0x11C:0x121);
    z.current=relative(im,z.update,patch?0xA2:0xA7,patch?0xA6:0xAB);
    z.finish=relative(im,z.update,patch?0x143:0x148,patch?0x147:0x14C);
    if(!linkedShape(im,z.advance,patch?PatchAdvanceSignature:NewAdvanceSignature)||
       !linkedShape(im,z.current,patch?PatchCurrentSignature:NewCurrentSignature)||
       !linkedShape(im,z.finish,patch?PatchFinishSignature:NewFinishSignature)){z.failure="interaction native shapes absent or ambiguous";return false;}
    U32 database=relative(im,z.current,patch?0xE:0xD,patch?0x12:0x11);
    U32 finishDB=relative(im,z.finish,patch?0x3C:0x33,patch?0x40:0x37);
    if(!database||database!=finishDB||
       (patch?!validateCacheGetter3663(im,database):
        (!im.code(database,NewDatabaseSignature.size)||!masked(im.base+database,NewDatabaseSignature)))){
        z.failure="linked dialogue rule-cache getter no longer matches";return false;
    }
    z.database=database;
    U32 world=relative(im,z.update,patch?0x5B:0x60,patch?0x5F:0x64);
    U32 rule=relative(im,database,patch?0xA:0x1D,patch?0xE:0x21);
    U32 stop=relative(im,z.update,patch?0x82:0x87,patch?0x86:0x8B);
    U32 invalidKey=relative(im,z.update,patch?0x8F:0x94,patch?0x93:0x98);
    U32 finished=relative(im,z.update,patch?0x149:0x14E,patch?0x14D:0x152);
    if(!world||!rule||!stop||!invalidKey||!finished||!im.accessible(world,8)||
       !im.accessible(rule,8)||!im.accessible(invalidKey,4)||!im.accessible(finished,4)||
       !im.code(stop,5)||im.base[stop]!=0xE9||!im.code(relative(im,stop,1,5),16)||
       !newCall(im,z.update,patch?0xA1:0xA6,z.current)||
       !newCall(im,z.update,patch?0x117:0x11C,z.advance)||
       !newCall(im,z.update,patch?0x142:0x147,z.finish)||
       (patch&&(!newCall(im,z.advance,0x39,database)||!newCall(im,z.advance,0x57,z.current)))){
        z.failure="interaction native call chain or data globals mismatch";return false;
    }
    z.symbols[DialogueSymWorld]=world;z.symbols[DialogueSymGame]=core.symbols[Sym_GameManager];
    z.symbols[DialogueSymRuleStore]=rule;z.symbols[DialogueSymStopVoice]=stop;
    z.symbols[DialogueSymInvalidVoiceKey]=invalidKey;z.symbols[DialogueSymFinishedResult]=finished;
    z.symbols[DialogueSymDatabase]=database;z.symbols[DialogueSymAdvance]=z.advance;
    z.symbols[DialogueSymCurrent]=z.current;z.symbols[DialogueSymFinish]=z.finish;
    const U8 updateUw[]={0x11,0x32,0x0f,0,0x32,0x78,0x44,0,0x2d,0x68,0x45,0,0x28,0x34,0x95,0,0x28,0x01,0x8c,0,0x1a,0xf0,0x18,0xe0,0x16,0xd0,0x14,0xc0,0x12,0x70,0x11,0x60,0x10,0x50,0,0};
    const U8 advanceUw[]={0x11,0x25,0x0a,0,0x25,0x01,0x37,0,0x16,0xf0,0x14,0xe0,0x12,0xd0,0x10,0xc0,0x0e,0x70,0x0d,0x60,0x0c,0x30,0x0b,0x50};
    const U8 currentUw[]={1,6,2,0,6,0x32,2,0x30};
    const U8 finishUw[]={0x11,0x22,0x0a,0,0x22,0x01,0x2f,0,0x1b,0xf0,0x19,0xe0,0x17,0xd0,0x15,0xc0,0x13,0x70,0x12,0x60,0x11,0x50,0x10,0x30};
    const U8 databaseUw[]={0x11,0x18,0x0a,0,0x18,0x64,0x13,0,0x18,0x54,0x12,0,0x18,0x34,0x10,0,0x18,0xb2,0x14,0xf0,0x12,0xe0,0x10,0x70};
    if(patch){
        if(!newUnwind(im,z.update,PatchUpdateSignature.size,PatchUpdateUnwind,sizeof(PatchUpdateUnwind))||
           !newUnwind(im,z.advance,PatchAdvanceSignature.size,PatchAdvanceUnwind,sizeof(PatchAdvanceUnwind))||
           !newUnwind(im,z.current,PatchCurrentSignature.size,PatchCurrentUnwind,sizeof(PatchCurrentUnwind))||
           !newUnwind(im,z.finish,PatchFinishSignature.size,PatchFinishUnwind,sizeof(PatchFinishUnwind))){
            z.failure="3663 interaction unwind or function boundaries changed";return false;
        }
    }else if(!newUnwind(im,z.update,NewUpdateSignature.size,updateUw,sizeof(updateUw))||
       !newUnwind(im,z.advance,NewAdvanceSignature.size,advanceUw,sizeof(advanceUw))||
       !newUnwind(im,z.current,NewCurrentSignature.size,currentUw,sizeof(currentUw))||
       !newUnwind(im,z.finish,NewFinishSignature.size,finishUw,sizeof(finishUw))||
       !newUnwind(im,z.database,NewDatabaseSignature.size,databaseUw,sizeof(databaseUw))){
        z.failure="3479 interaction unwind or function boundaries changed";return false;
    }
    z.ready=true;z.failure=nullptr;return true;
}
inline bool resolveDialogue(const Image&im,const Resolved&core,DialogueResolved&z) {
    z=DialogueResolved{};
    U32*dest[]={&z.input,&z.update,&z.advance,&z.current,&z.finish,&z.database};
    const DialoguePattern*p[]={&DialogueInputPattern,&DialogueUpdatePattern,&DialogueAdvancePattern,
        &DialogueCurrentPattern,&DialogueFinishPattern,&DialogueDatabasePattern};
    for(U32 i=0;i<5;++i){*dest[i]=unique(im,p[i]->shape);
        if(!*dest[i]){z.failure="dialogue function shape missing or ambiguous; cutscene support retained";return false;}}
    for(U32 i=0;i<5;++i)if(!dialogueReferences(im,*dest[i],*p[i],z)){
        z.failure="dialogue cross-reference or unwind validation failed; cutscene support retained";return false;}
    // The cache getter is a repeated generic function shape. Resolve it only
    // through the agreeing calls in the unique dialogue functions, not by
    // accepting an arbitrary match of that generic shape.
    z.database=z.symbols[DialogueSymDatabase];
    if(!im.code(z.database,DialogueDatabasePattern.shape.size)||
       !masked(im.base+z.database,DialogueDatabasePattern.shape)||
       !dialogueReferences(im,z.database,DialogueDatabasePattern,z)){
        z.failure="linked dialogue database getter failed validation";return false;
    }
    if(z.input+0x172!=core.skipSemantic||z.symbols[DialogueSymGame]!=core.symbols[Sym_GameManager]||
       z.symbols[DialogueSymAdvance]!=z.advance||z.symbols[DialogueSymCurrent]!=z.current||
       z.symbols[DialogueSymFinish]!=z.finish||z.symbols[DialogueSymDatabase]!=z.database){
        z.failure="dialogue and cinematic routes do not agree; cutscene support retained";return false;}
    U32 stop=z.symbols[DialogueSymStopVoice];
    if(im.base[stop]!=0xE9||!executableRange(im,relative(im,stop,1,5),16)){
        z.failure="native dialogue voice-stop thunk not recognized; cutscene support retained";return false;}
    z.ready=true;z.failure=nullptr;return true;
}
}
