// Game-file-free regression for adaptive native dialogue contracts. No fixture
// code is executed: the production resolver and bounded record reader are used.
#include <cstdlib>
#include <iostream>
#include <vector>
#include "../source/Dialogue.h"
using namespace crimson;
namespace {
unsigned checks=0;
void check(bool value,const char*label){++checks;if(!value){std::cerr<<"FAIL "<<label<<'\n';std::exit(1);}}
static U8*memoryBegin=nullptr;static U32 memorySize=0;
bool readable(const void*p,U32 n){auto a=(U64)p,b=(U64)memoryBegin;return a>=b&&a-b<=memorySize&&n<=memorySize-(a-b);}
struct Fixture {
    static constexpr U32 Update=0x2000,Advance=0x3000,Current=0x5000,Finish=0x6000,Database=0x7000,Witness=0x9000;
    static constexpr U32 Store=0x11000,Default=0x11010;
    std::vector<U8> data=std::vector<U8>(0x20000,0);Image im;Resolved core;
    U32 rows=0x110,witnessSize=97;
    Fixture(){
        im.base=data.data();im.size=(U32)data.size();im.sectionCount=2;
        im.sections[0]={0x1000,0xF000,0x20000000u,{}};im.sections[1]={0x10000,0x10000,0,{}};
        im.exceptionRva=0x18000;im.exceptionSize=6*12;
        core.profile=1;core.symbols[Sym_GameManager]=0x11200;
        install(0,Update,LatestUpdateBytes,sizeof(LatestUpdateBytes),LatestUpdateUnwind,sizeof(LatestUpdateUnwind));
        install(1,Advance,LatestAdvanceBytes,sizeof(LatestAdvanceBytes),LatestAdvanceUnwind,sizeof(LatestAdvanceUnwind));
        install(2,Current,LatestCurrentBytes,sizeof(LatestCurrentBytes),LatestCurrentUnwind,sizeof(LatestCurrentUnwind));
        install(3,Finish,LatestFinishBytes,sizeof(LatestFinishBytes),LatestFinishUnwind,sizeof(LatestFinishUnwind));
        install(4,Database,LatestDatabaseBytes,sizeof(LatestDatabaseBytes),LatestDatabaseUnwind,sizeof(LatestDatabaseUnwind));
        U8*e=data.data()+im.exceptionRva+5*12;put32(e,Witness);put32(e+4,Witness+0x400);put32(e+8,0x18600);data[0x18600]=1;
        static const U8 proof[]={0x8B,0xD5,0x48,0x8B,0x0D,0x00,0x00,0x00,0x00,0xE8,0x00,0x00,0x00,0x00,0x48,0x8B,0x0D,0x00,0x00,0x00,0x00,0x48,0x85,0xC0,0x48,0x0F,0x45,0xC8,0x8B,0x43,0x2C,0x39,0x81,0x00,0x00,0x00,0x00,0x0F,0x86,0x00,0x00,0x00,0x00,0x8B,0xD5,0x48,0x8B,0x0D,0x00,0x00,0x00,0x00,0xE8,0x00,0x00,0x00,0x00,0x48,0x8B,0x15,0x00,0x00,0x00,0x00,0x48,0x85,0xC0,0x48,0x0F,0x45,0xD0,0x44,0x8B,0x4B,0x2C,0x4B,0x8D,0x0C,0xC9,0x48,0xC1,0xE1,0x04,0x48,0x8B,0x92,0x00,0x00,0x00,0x00,0x48,0x03,0xD1,0x44,0x8B,0x42,0x70};copy(data.data()+Witness+0x100,proof,sizeof(proof));
        for(U32 off:{0xA7u,0x12Fu})rel(Update,off,off+4,Current);
        rel(Update,0x11D,0x121,Advance);rel(Update,0x148,0x14C,Finish);rel(Update,0x1FF,0x203,Finish);
        rel(Advance,0x68,0x6C,Current);
        for(U32 off:{0x24Du,0x2CEu,0x325u,0x8B1u})cache(Update+off);
        for(U32 off:{0x33u,0x122Eu,0x12A5u})cache(Advance+off);
        cache(Current+0xC);cache(Finish+0x27);cache(Finish+0x211);
        rel(Update,0x60,0x64,0x11100);rel(Update,0x87,0x8B,0x8000);rel(Update,0x94,0x98,0x11110);rel(Update,0x14E,0x152,0x11120);
        data[0x8000]=0xE9;rel(0x8000,1,5,0x8100);
        fixWitness(false);setRows(rows);
    }
    void install(U32 i,U32 r,const U8*b,U32 size,const U8*u,U32 us){
        copy(data.data()+r,b,size);U8*e=data.data()+im.exceptionRva+i*12;put32(e,r);put32(e+4,r+size);put32(e+8,0x18100+i*0x80);copy(data.data()+0x18100+i*0x80,u,us);
    }
    void rel(U32 r,U32 offset,U32 next,U32 target){put32(data.data()+r+offset,target-r-next);}
    void cache(U32 r){rel(r,3,7,Store);rel(r,8,12,Database);rel(r,15,19,Default);}
    void fixWitness(bool shortBranch){
        U32 r=Witness+0x100;
        if(shortBranch){for(U32 i=0;i<54;++i)data[r+39+i]=data[r+43+i];data[r+37]=0x76;data[r+38]=100;witnessSize=93;}
        else rel(r,39,43,Witness+0x300);
        U32 suffix=shortBranch?39:43;
        rel(r,5,9,Store);rel(r,10,14,Database);rel(r,17,21,Default);
        rel(r+suffix,5,9,Store);rel(r+suffix,10,14,Database);rel(r+suffix,17,21,Default);
        put32(data.data()+r+33,rows+8);put32(data.data()+r+suffix+43,rows);
    }
    void setRows(U32 value){
        rows=value;
        for(U32 off:{0x278u,0x2F6u,0x8D9u})put32(data.data()+Update+off,value);
        put32(data.data()+Current+0x39,value);put32(data.data()+Advance+0x5C,value);put32(data.data()+Finish+0x4F,value);
        put32(data.data()+Witness+0x100+33,value+8);put32(data.data()+Witness+0x100+(witnessSize==93?39:43)+43,value);
    }
    bool resolve(DialogueResolved*result=nullptr){DialogueResolved z;U32 update=adaptiveDialogueUpdate(im);
        bool ok=update&&resolveDialogue3850(im,core,z,update);if(result)*result=z;return ok;}
};
void rejectChanged(U32 r,U8 xorValue,const char*name){Fixture f;f.data[r]^=xorValue;check(!f.resolve(),name);}
}
int main(){
    {DialogueResolved z;check(z.ruleRowsOffset==0x120,"legacy default row offset");}
    {Fixture f;DialogueResolved z;check(f.resolve(&z)&&z.ruleRowsOffset==0x110,"baseline contracts and modern row offset");}
    {Fixture f;f.setRows(0x118);check(f.resolve(),"coordinated moved row vector");}
    {Fixture f;f.setRows(0x150);check(f.resolve(),"new aligned row vector discovered");}
    {Fixture f;f.fixWitness(true);check(f.resolve(),"short bounds branch witness");}
    {Fixture f;f.data[Fixture::Update+0x2EB]=0x3C;f.data[Fixture::Update+0x8CB]=0x41;f.data[Fixture::Update+0x8CE]=0x3C;check(f.resolve(),"equivalent scale-one addressing");}
    rejectChanged(Fixture::Update+0x8CB,1,"non-equivalent REX addressing");
    rejectChanged(Fixture::Update+0x3E,1,"changed hooked body opcode");
    rejectChanged(Fixture::Current+0x39,8,"current row disagrees");
    rejectChanged(Fixture::Advance+0x5C,8,"advance row disagrees");
    rejectChanged(Fixture::Finish+0x4F,8,"finish row disagrees");
    {Fixture f;f.setRows(0x119);check(!f.resolve(),"unaligned row vector");}
    {Fixture f;f.setRows(0x408);check(!f.resolve(),"unbounded row vector");}
    rejectChanged(Fixture::Advance+0xF1,8,"context history pointer changed");
    rejectChanged(Fixture::Advance+0x12D,4,"context history capacity changed");
    rejectChanged(Fixture::Advance+0x34C,1,"record eligibility kind changed");
    rejectChanged(Fixture::Finish+0x14C,1,"completion flag changed");
    rejectChanged(0x18100+0x80+6,1,"dependency unwind changed");
    rejectChanged(Fixture::Advance+sizeof(LatestAdvanceBytes)-1,1,"dependency epilogue changed");
    rejectChanged(Fixture::Advance+0x122Eu+3,8,"secondary cache store disagrees");
    rejectChanged(Fixture::Finish+0x211+15,8,"secondary cache default disagrees");
    rejectChanged(Fixture::Update+0x1FF,1,"second finish call disagrees");
    rejectChanged(Fixture::Witness+0x100+33,4,"row count displacement disagrees");
    {Fixture f;f.rel(Fixture::Witness+0x100,39,43,Fixture::Witness+0x140);check(!f.resolve(),"bounds branch enters row read");}
    {Fixture f;copy(f.data.data()+0xA000,f.data.data()+Fixture::Update,sizeof(LatestUpdateBytes));check(!f.resolve(),"ambiguous update rejected");}
    {Fixture f;copy(f.data.data()+0xA000,f.data.data()+Fixture::Witness+0x100,97);check(f.resolve(),"unreferenced count-reader duplicate");}
    {Fixture f; // Native dependency may gain internal bytes before its ABI epilogue.
        U32 end=Fixture::Advance+sizeof(LatestAdvanceBytes);U8 epilogue[20];copy(epilogue,f.data.data()+end-20,20);copy(f.data.data()+end-20+16,epilogue,20);
        for(U32 i=0;i<16;++i)f.data[end-20+i]=0x90;
        put32(f.data.data()+f.im.exceptionRva+12+4,end+16);check(f.resolve(),"native dependency body extent can grow");}
    for(U32 rows:{0x118u,0x150u}){Fixture f;f.setRows(rows);DialogueResolved z;check(f.resolve(&z),"resolve dynamic reader fixture");
        Behavior core;core.image=f.im;core.resolved=f.core;core.readable=readable;memoryBegin=f.data.data();memorySize=(U32)f.data.size();
        Dialogue dialogue;dialogue.core=&core;dialogue.resolved=z;
        auto pointer=[&](U32 at,U32 destination){U64 p=(U64)(f.data.data()+destination);copy(f.data.data()+at,&p,8);};
        pointer(Fixture::Store,0x14000);pointer(0x14018,0x14100);put32(f.data.data()+0x14020,1);
        pointer(0x14120,0x15000);pointer(0x15000+rows,0x16000);put32(f.data.data()+0x15000+rows+8,1);
        U8 context[128]{};check(dialogue.record(context)==f.data.data()+0x16000,"reader uses resolved row vector");
        put32(context+8,1);check(dialogue.record(context)==nullptr,"reader enforces resolved row count");
        put32(context+8,0);put32(f.data.data()+0x15000+rows+8,65537);check(dialogue.record(context)==nullptr,"reader bounds row extent");
    }
    std::cout<<"PASS "<<checks<<" adaptive dialogue contract assertions\n";
}
