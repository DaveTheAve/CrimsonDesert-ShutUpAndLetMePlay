// Synthetic sequence contract tests: no game file and no native code execution.
// The fixture uses reviewed instruction shapes with controlled call targets,
// object operands and unwind metadata. It exercises the production resolver.
#include <array>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <vector>
#include "../source/Sequencer.h"
using namespace crimson;
static U32 checks=0;
#define CHECK(x) do { ++checks; if(!(x)) throw std::runtime_error("sequence contract line " + std::to_string(__LINE__) + ": " #x); } while(0)
struct Fixture {
    static constexpr U32 Input=0x1000,Helper=0x1200,Skip=0x2000,Finish=0x3000,Callback=0x4000,State=0x8000;
    std::vector<U8> bytes=std::vector<U8>(65536,0);
    Image image;
    DialogueResolved dialogue;
    Fixture(bool patch) {
        image.base=bytes.data();image.size=(U32)bytes.size();image.sectionCount=2;
        image.sections[0].rva=0x1000;image.sections[0].size=0x6000;image.sections[0].characteristics=0x60000020;
        image.sections[1].rva=0x8000;image.sections[1].size=0x3000;image.sections[1].characteristics=0x40000040;
        image.exceptionRva=0x9000;image.exceptionSize=36;
        copy(bytes.data()+Input,NewInputBytes+0x168,52);
        copy(bytes.data()+Helper,NewSequenceHelperBytes,sizeof(NewSequenceHelperBytes));
        copy(bytes.data()+Skip,patch?PatchSequenceSkipBytes:NewSequenceSkipBytes,sizeof(NewSequenceSkipBytes));
        copy(bytes.data()+Finish,patch?PatchSequenceFinishBytes:NewSequenceFinishBytes,sizeof(NewSequenceFinishBytes));
        rel(Input,43,47,Helper);rel(Helper,0x6B,0x6F,Skip);
        rel(Skip,0x1B0,0x1B4,Callback);bytes[Callback]=0xE9;rel(Callback,1,5,Finish);
        rel(Skip,0x1D7,0x1DB,State);rel(Skip,0x21B,0x21F,State);
        const U8 helperUw[]={0x11,0x17,0x06,0,0x17,0x64,0x14,0,0x17,0x34,0x13,0,0x17,0xf2,0x10,0x70};
        const U8 skipUw[]={0x11,0x23,0x0d,0,0x23,0x68,0x0b,0,0x1e,0x64,0x20,0,0x1e,0x34,0x1f,0,0x1e,0x01,0x18,0,0x13,0xf0,0x11,0xe0,0x0f,0xc0,0x0d,0x70,0x0c,0x50,0,0};
        const U8 finishUw[]={0x11,0x10,0x08,0,0x10,0x34,0x11,0,0x10,0x92,0x0c,0xf0,0x0a,0xe0,0x08,0x70,0x07,0x60,0x06,0x50};
        function(0,Helper,sizeof(NewSequenceHelperBytes),helperUw,sizeof(helperUw));
        function(1,Skip,sizeof(NewSequenceSkipBytes),skipUw,sizeof(skipUw));
        function(2,Finish,sizeof(NewSequenceFinishBytes),finishUw,sizeof(finishUw));
        dialogue.inputReady=true;dialogue.inputSkip=Input;dialogue.inputHelper=Helper;
        // Optional NPC support is deliberately unavailable. Native sequence
        // input remains independently verifiable.
        dialogue.ready=false;
    }
    void rel(U32 r,U32 operand,U32 next,U32 target){put32(bytes.data()+r+operand,target-(r+next));}
    void function(U32 index,U32 r,U32 n,const U8*uw,U32 size) {
        U32 entry=image.exceptionRva+index*12,metadata=0x9200+index*64;
        put32(bytes.data()+entry,r);put32(bytes.data()+entry+4,r+n);put32(bytes.data()+entry+8,metadata);
        copy(bytes.data()+metadata,uw,size);
    }
    bool resolve(){SequencerResolved sequence;bool ok=resolveSequencer3479(image,dialogue,sequence);
        CHECK(sequence.ready==ok);if(ok){CHECK(sequence.skip==Skip);CHECK(sequence.finish==Finish);CHECK(sequence.symbols[SequencerSymStateFacade]==State);}return ok;}
};
int main(){try {
    for(bool patch:{false,true}) {
        {Fixture f(patch);CHECK(f.resolve());}
        // Every accepted displacement is four-byte aligned and stays in the
        // permitted member-offset window. This includes both observed layouts.
        for(U32 field=0x200;field<=0x3FC;field+=4){Fixture f(patch);put32(f.bytes.data()+Fixture::Skip+0x1F4,field);CHECK(f.resolve());}
        for(U32 field:{0u,0x1FCu,0x1FFu,0x201u,0x289u,0x291u,0x3FDu,0x400u,0xFFFFFFFCu}){
            Fixture f(patch);put32(f.bytes.data()+Fixture::Skip+0x1F4,field);CHECK(!f.resolve());}
        // A wider operand allowance must not permit changed load/store
        // semantics, game mode fields consumed by the mod, broken callback
        // links, inconsistent bookkeeping, or incompatible native unwind.
        {Fixture f(patch);f.bytes[Fixture::Skip+0x1F2]=0x11;CHECK(!f.resolve());}
        {Fixture f(patch);f.bytes[Fixture::Skip+0x224]^=1;CHECK(!f.resolve());}
        {Fixture f(patch);f.bytes[Fixture::Finish+0x10C]^=1;CHECK(!f.resolve());}
        {Fixture f(patch);f.rel(Fixture::Callback,1,5,Fixture::Helper);CHECK(!f.resolve());}
        {Fixture f(patch);f.rel(Fixture::Skip,0x21B,0x21F,Fixture::State+8);CHECK(!f.resolve());}
        {Fixture f(patch);f.bytes[0x9240+4]^=1;CHECK(!f.resolve());}
        {Fixture f(patch);put32(f.bytes.data()+f.image.exceptionRva+16,Fixture::Skip+704);CHECK(!f.resolve());}
        {Fixture f(patch);f.dialogue.inputReady=false;CHECK(!f.resolve());}
    }
    std::cout<<"PASS synthetic sequence contracts: "<<checks<<" assertions; aligned native settings shifts accepted, unrelated changes rejected\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
