// Offline, read-only native contract inspector. Does not launch the game,
// load DLLs, invoke native routines, hook code or alter the supplied file.
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>
#include "../source/Sequencer.h"
using namespace crimson;
namespace {
constexpr U64 MaxFileBytes=1024ull*1024*1024;
constexpr U32 MaxImageBytes=1024u*1024*1024;
void require(bool condition,const char*why){if(!condition)throw std::runtime_error(why);}
void readAt(std::ifstream&in,U64 offset,U8*destination,U32 length,U64 fileBytes){
    require(offset<=fileBytes&&length<=fileBytes-offset,"file extent is truncated");
    in.seekg(static_cast<std::streamoff>(offset));
    require(bool(in),"cannot seek in input");
    in.read(reinterpret_cast<char*>(destination),length);
    require(bool(in),"cannot read input");
}
std::vector<U8> mapImage(const char*path,Image&image){
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    require(bool(in),"cannot open input");
    auto length=in.tellg();require(length>=64&&static_cast<U64>(length)<=MaxFileBytes,"input size outside inspection bounds");
    U64 fileBytes=static_cast<U64>(length);
    U32 headerBytes=static_cast<U32>(std::min<U64>(Image::MaxHeaderBytes,fileBytes));
    std::vector<U8> header(headerBytes);
    readAt(in,0,header.data(),headerBytes,fileBytes);
    if(!parseImage(header.data(),image,headerBytes))throw std::runtime_error(image.failure);
    require(image.headerSize<=headerBytes&&image.size<=MaxImageBytes,"mapped image/header exceeds inspection bounds");
    U32 nt=u32(header.data()+0x3c),table=nt+24+u16(header.data()+nt+20);
    std::vector<U8> mapped(image.size,0);
    std::copy_n(header.data(),image.headerSize,mapped.data());
    for(U32 i=0;i<image.sectionCount;++i){
        const U8*s=header.data()+table+40*i;
        U32 rawSize=u32(s+16),raw=u32(s+20);
        if(!rawSize)continue;
        require(raw>=image.headerSize&&U64(raw)+rawSize<=fileBytes,"section raw extent outside input");
        const auto&section=image.sections[i];
        U32 bytes=std::min(rawSize,section.size);
        if(bytes)readAt(in,raw,mapped.data()+section.rva,bytes,fileBytes);
    }
    return mapped;
}
void status(const char*name,bool ok,const char*why){
    std::cout<<name<<": "<<(ok?"verified":(why?why:"unavailable"))<<'\n';
}
}
int main(int argc,char**argv){
    if(argc!=2){std::cerr<<"Usage: inspect_compatibility <path-to-game-executable>\n";return 2;}
    try{
        Image image;
        auto mapped=mapImage(argv[1],image);
        image.base=mapped.data();
        if(!validateImageMemory(image,nullptr))throw std::runtime_error(image.failure);
        std::cout<<"Static PE inspection only; no game code executed.\n";
        std::cout<<"PE timestamp: 0x"<<std::hex<<image.timestamp<<"; image bytes: 0x"<<image.size<<std::dec<<'\n';
        Resolved core;
        bool ok=resolve(image,core)||resolve3479(image,core);
        status("Cutscene",ok,core.failure);
        if(!ok){
            // Identify which core anchors require review, not inferred new addresses.
            for(const auto&name:{std::pair<const char*,const Signature*>{"Modern interaction",&NewInteractionSignature},
                    {"Modern appearance",&NewAppearanceSignature},{"Modern style setter",&NewSetAppearanceSignature}}){
                bool matched=unique(image,*name.second)!=0;
                status(name.first,matched,"missing or ambiguous");
            }
            return 1;
        }
        DialogueResolved dialogue;SequencerResolved sequence;
        bool npc=core.profile==1?resolveDialogue3479(image,core,dialogue):resolveDialogue(image,core,dialogue);
        bool seq=core.profile==1?resolveSequencer3479(image,dialogue,sequence):resolveSequencer(image,dialogue,sequence);
        status("Shared input",dialogue.inputReady||(!core.profile&&npc),dialogue.failure);
        status("NPC dialogue",npc,dialogue.failure);status("Sequencer dialogue",seq,sequence.failure);
        std::cout<<"Native profile: "<<unsigned(core.profile)<<"; dialogue cache layout: "<<unsigned(dialogue.cacheLayout)<<'\n';
        if(npc)std::cout<<"Verified dialogue record table offset: 0x"<<std::hex<<dialogue.ruleRowsOffset<<std::dec<<'\n';
        std::cout<<"This result verifies static contracts only, not hook installation or in-game behavior.\n";
        return npc&&seq?0:1;
    }catch(const std::exception&e){std::cerr<<"Inspection rejected: "<<e.what()<<'\n';return 2;}
}
