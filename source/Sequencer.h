#pragma once
#include "Dialogue.h"
#include "SequencerSignatures.h"
namespace crimson {
struct SequencerResolved {
    U32 skip=0,finish=0,symbols[SequencerSymbolCount]{};
    bool ready=false;
    const char* failure="sequencer route not resolved";
};
inline bool sequencerReferences(const Image&im,U32 r,const DialoguePattern&p,SequencerResolved&z){
    for(U32 i=0;i<p.refCount;++i){const auto&q=p.refs[i];U32 target=relative(im,r,q.displacement,q.next);
        if(q.symbol>=SequencerSymbolCount||!target||!im.range(target,8)||
           (q.executable&&!executableRange(im,target,5)))return false;
        U32&v=z.symbols[q.symbol];if(v&&v!=target)return false;v=target;}
    return dialogueUnwind(im,r,p);
}

inline bool resolveSequencer3479(const Image&im,const DialogueResolved&dialogue,SequencerResolved&z){
    z=SequencerResolved{};
    if(!dialogue.inputReady){z.failure="shared native input hook not verified";return false;}
    // The native input branch provides the actor-helper address, which in
    // turn provides the native sequence endpoint. Follow those validated
    // calls instead of rejecting a second copy of an otherwise generic method.
    U32 helper=dialogue.inputHelper;
    if(!linkedShape(im,helper,NewSequenceHelperSignature)||!newCall(im,dialogue.inputSkip,42,helper)){
        z.failure="updated sequencer input/actor helper call chain changed";return false;
    }
    z.skip=relative(im,helper,0x6B,0x6F);
    if(!im.code(z.skip,NewSequenceSkipSignature.size)){
        z.failure="native sequence endpoint outside executable code";return false;
    }
    U32 callbackTarget=relative(im,z.skip,0x1B0,0x1B4);
    z.finish=im.code(callbackTarget,5)&&im.base[callbackTarget]==0xE9?relative(im,callbackTarget,1,5):0;
    // The endpoint and callback use game-owned sequence bookkeeping. These
    // fields are never dereferenced by the mod. Accept coordinated, bounded
    // displacement shifts only where BOTH native functions agree. The scalar
    // settings load at +0x1F0 is also entirely native: its instruction, source
    // pointer chain and destination remain exact, while its aligned field can
    // move within a bounded member-offset window. This avoids rejecting a game
    // update for a field the mod neither addresses nor interprets. In 4014 the
    // field moved from +0x288 to +0x290 without changing the native route.
    U8 skipMask[sizeof(PatchSequenceSkipMask)],finishMask[sizeof(PatchSequenceFinishMask)];
    const U32 skipFields[]={0x100u,0x1E8u,0x1F4u},finishFields[]={0x10Cu,0x1A7u,0x1B4u,0x1BFu};
    auto shape=[&](const U8*skipBytes,const U8*skipBaseMask,const U8*finishBytes,const U8*finishBaseMask){
        copy(skipMask,skipBaseMask,sizeof(skipMask));copy(finishMask,finishBaseMask,sizeof(finishMask));
        for(U32 off:skipFields)for(U32 i=0;i<4;++i)skipMask[off+i]=0;
        for(U32 off:finishFields)for(U32 i=0;i<4;++i)finishMask[off+i]=0;
        Signature skipShape={skipBytes,skipMask,sizeof(skipMask),nullptr,0};
        Signature finishShape={finishBytes,finishMask,sizeof(finishMask),nullptr,0};
        return linkedShape(im,z.skip,skipShape)&&linkedShape(im,z.finish,finishShape);
    };
    static_assert(sizeof(NewSequenceSkipMask)==sizeof(PatchSequenceSkipMask)&&
                  sizeof(NewSequenceFinishMask)==sizeof(PatchSequenceFinishMask));
    bool verified=shape(NewSequenceSkipBytes,NewSequenceSkipMask,NewSequenceFinishBytes,NewSequenceFinishMask)||
                  shape(PatchSequenceSkipBytes,PatchSequenceSkipMask,PatchSequenceFinishBytes,PatchSequenceFinishMask);
    if(verified){
        U32 phase=u32(im.base+z.skip+0x100),result=u32(im.base+z.finish+0x1A7);
        U32 facade=u32(im.base+z.skip+0x1E8);
        verified=phase>=0x200&&phase<0x400&&result>phase&&result-phase<=0x40&&!(result&3)&&
          u32(im.base+z.finish+0x10C)==phase&&u32(im.base+z.finish+0x1BF)==phase&&
          u32(im.base+z.finish+0x1B4)==result&&facade>=0x1000&&facade<=0x1100&&!(facade&7);
    }
    if(!verified){z.failure="linked sequence endpoint or coordinated bookkeeping layout changed";return false;}
    U32 nativeSetting=u32(im.base+z.skip+0x1F4);
    if(nativeSetting<0x200||nativeSetting>0x3FC||(nativeSetting&3)){
        z.failure="native sequence settings field outside supported aligned range";return false;
    }
    U32 state=relative(im,z.skip,0x1D7,0x1DB);
    U32 state2=relative(im,z.skip,0x21B,0x21F);
    if(!state||state!=state2||!im.accessible(state,8)){
        z.failure="updated sequencer state facade no longer agrees";return false;
    }
    U32 callback=relative(im,z.skip,0x1B0,0x1B4);
    if(!callback||!im.code(callback,5)||im.base[callback]!=0xE9||
       relative(im,callback,1,5)!=z.finish){
        z.failure="updated native sequencer completion callback changed";return false;
    }
    z.symbols[SequencerSymStateFacade]=state;
    z.symbols[SequencerSymCallback]=callback;
    const U8 skipUw[]={0x11,0x23,0x0d,0,0x23,0x68,0x0b,0,0x1e,0x64,0x20,0,0x1e,0x34,0x1f,0,0x1e,0x01,0x18,0,0x13,0xf0,0x11,0xe0,0x0f,0xc0,0x0d,0x70,0x0c,0x50,0,0};
    const U8 finishUw[]={0x11,0x10,0x08,0,0x10,0x34,0x11,0,0x10,0x92,0x0c,0xf0,0x0a,0xe0,0x08,0x70,0x07,0x60,0x06,0x50};
    const U8 helperUw[]={0x11,0x17,0x06,0,0x17,0x64,0x14,0,0x17,0x34,0x13,0,0x17,0xf2,0x10,0x70};
    if(!newUnwind(im,z.skip,NewSequenceSkipSignature.size,skipUw,sizeof(skipUw))||
       !newUnwind(im,z.finish,NewSequenceFinishSignature.size,finishUw,sizeof(finishUw))||
       !newUnwind(im,helper,NewSequenceHelperSignature.size,helperUw,sizeof(helperUw))){
        z.failure="updated sequencer function boundary or unwind changed";return false;
    }
    z.ready=true;z.failure=nullptr;return true;
}
inline bool resolveSequencer(const Image&im,const DialogueResolved&dialogue,SequencerResolved&z){
    z=SequencerResolved{};
    if(!dialogue.ready){z.failure="shared native input route unavailable";return false;}
    z.skip=unique(im,SequencerSkipPattern.shape);z.finish=unique(im,SequencerFinishPattern.shape);
    if(!z.skip||!z.finish){z.failure="sequencer Skip or completion shape missing or ambiguous";return false;}
    if(!sequencerReferences(im,z.skip,SequencerSkipPattern,z)||!sequencerReferences(im,z.finish,SequencerFinishPattern,z)){
        z.failure="sequencer cross-reference or unwind validation failed";return false;}
    // This CALL is inside the fully verified native fixed/normal Skip branch.
    // The mod never calls the endpoint itself; the native input callback retains
    // its event checks, live actor handle acquisition, lifetime and arguments.
    if(!im.code(dialogue.input,0x244)||im.base[dialogue.input+0x23F]!=0xE8||
       relative(im,dialogue.input,0x240,0x244)!=z.skip){
        z.failure="native Skip input does not reach the verified sequencer route";return false;}
    U32 callback=z.symbols[SequencerSymCallback];
    if(!im.code(callback,5)||im.base[callback]!=0xE9||relative(im,callback,1,5)!=z.finish){
        z.failure="native sequencer completion callback does not agree";return false;}
    z.ready=true;z.failure=nullptr;return true;
}
struct SequencerStats {
    U32 prompts=0,verified=0,forwarded=0,modeExit=0,guards=0,preUnlocks=0,inputShows=0,cleanup=0;
    U32 mode0Prompts=0,mode2Prompts=0,lastMode=255,lastRequestMode=255;
    U32 appearanceModes[6]{},inputModes[6]{};
};
struct Sequencer {
    Dialogue*dialogue=nullptr;
    SequencerResolved resolved;
    SequencerStats counters;
    U32 dirty=0;
    void count(U32&v){__atomic_fetch_add(&v,1,__ATOMIC_RELAXED);__atomic_store_n(&dirty,1,__ATOMIC_RELEASE);}
    static U32 slot(U8 mode){return mode<=4?mode:5;}
    static bool supported(U8 mode){return mode==0||mode==2;}
    bool active()const{return dialogue&&(dialogue->active()||__atomic_load_n(&dialogue->inputEnabled,__ATOMIC_ACQUIRE))&&resolved.ready;}
    SequencerStats snapshot()const{
        SequencerStats s;
#define GET(f) s.f=__atomic_load_n(&counters.f,__ATOMIC_RELAXED)
        GET(prompts);GET(verified);GET(forwarded);GET(modeExit);GET(guards);GET(preUnlocks);GET(inputShows);GET(cleanup);
        GET(mode0Prompts);GET(mode2Prompts);GET(lastMode);GET(lastRequestMode);
#undef GET
        for(U32 i=0;i<6;++i){s.appearanceModes[i]=__atomic_load_n(&counters.appearanceModes[i],__ATOMIC_RELAXED);
            s.inputModes[i]=__atomic_load_n(&counters.inputModes[i],__ATOMIC_RELAXED);}
        return s;
    }
    // No cached actor, stage, or UI object is dereferenced by this route. The
    // native input handler reacquires the live sequencer target on each hold.
    bool readyMode(U8 mode)const{
        if(!active()||!supported(mode))return false;
        Behavior*c=dialogue->core;
        void*facade=dialogue->ptr(c->image.base+resolved.symbols[SequencerSymStateFacade],0);
        if(!dialogue->ok(facade,8))return false;void*state=dialogue->ptr(facade,0);
        if(!dialogue->ok(state,dialogue->core->resolved.profile==1?0x10B8u:0x1080u))return false;
        void*manager=dialogue->ptr(c->image.base+c->resolved.symbols[Sym_GameManager],0);
        return dialogue->ok(manager,0x98)&&dialogue->ptr(manager,0x90)==state&&
            ((U8*)state)[dialogue->core->resolved.profile==1?0x10B6:0x107E]==mode&&
            !((U8*)state)[dialogue->core->resolved.profile==1?0x10B5:0x107D];
    }
    void beforeInteraction(void*self,U8 enabled){
        if(!dialogue||!enabled||!readyMode(dialogue->core->mode()))return;
        void*w=nullptr,*g=nullptr;
        if(dialogue->fixedViews(self,w,g,false)){dialogue->core->show(w);count(counters.preUnlocks);}
    }
    void afterInteraction(void*self,U8 enabled){
        if(!active())return;U8 mode=dialogue->core->mode();
        if(!supported(mode))return;void*w=nullptr,*g=nullptr;
        if(!dialogue->fixedViews(self,w,g,enabled!=0))return;
        if(enabled&&readyMode(mode)){dialogue->core->show(w);dialogue->core->show(g);count(counters.inputShows);}
        else if(!enabled){dialogue->core->hide(w);count(counters.cleanup);}
    }
    void afterAppearance(void*self,U8 enabled){
        if(!dialogue||!dialogue->core)return;U8 mode=dialogue->core->mode();
        count(counters.appearanceModes[slot(mode)]);__atomic_store_n(&counters.lastMode,(U32)mode,__ATOMIC_RELAXED);
        if(!enabled||!readyMode(mode))return;
        void*w=nullptr,*g=nullptr;RootState before;
        if(!dialogue->fixedViews(self,w,g,true)||!dialogue->core->root(g,before)){count(counters.guards);return;}
        Behavior*c=dialogue->core;c->show(w);c->show(g);c->setAppearance(g,1);count(counters.prompts);
        count(mode==0?counters.mode0Prompts:counters.mode2Prompts);
        RootState after;if(c->root(g,after)&&after.appear==1&&after.disappear==0)count(counters.verified);
    }
    bool input(void*self,void*event,void*guide,U8 phase){
        if(!dialogue||!dialogue->core)return false;U8 mode=dialogue->core->mode();
        count(counters.inputModes[slot(mode)]);
        if(!active()||!supported(mode)||!dialogue->ok(self,0x360)||guide!=dialogue->ptr(self,0x2C0))return false;
        // Non-completion phases stay entirely native. The actual hold duration
        // and progress state are neither replaced nor synthesized.
        if(phase!=0)return false;
        __atomic_store_n(&counters.lastRequestMode,(U32)mode,__ATOMIC_RELAXED);
        void*w=nullptr,*g=nullptr;
        if(!readyMode(mode)||!(((U8*)self)[0x35C]&2)||!dialogue->fixedViews(self,w,g,true)||
           ((U8*)w)[0xBE]||((U8*)g)[0xBE]||!dialogue->ok(event,8)){count(counters.guards);return true;}
        U32 n=u32((U8*)self+0x230);void**events=(void**)dialogue->ptr(self,0x228);bool found=false;
        if(n&&n<=1024&&dialogue->ok(events,n*8))for(U32 i=0;i<n;++i)if(events[i]==event)found=true;
        if(!found){count(counters.guards);return true;}
        count(counters.forwarded);
        // Do not feed a sequencer conversation into interaction-dialogue advance.
        // This exact native callback already handles both Skip widgets and owns
        // the sequence transition. It still validates the event and actor handle.
        dialogue->originalInput(self,event,guide,phase);
        if(dialogue->core->mode()!=mode)count(counters.modeExit);
        return true;
    }
};
}
