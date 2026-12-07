#include <AudioToolbox/AudioToolbox.h>
#include <AudioUnit/AudioUnit.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreMIDI/CoreMIDI.h>
#include <iostream>
static constexpr OSType four(char a,char b,char c,char d){return (OSType(a)<<24)|(OSType(b)<<16)|(OSType(c)<<8)|OSType(d);}
static OSStatus midiOut(void*,const AudioTimeStamp*,UInt32,const MIDIPacketList*){return noErr;}
int main()
{
    AudioComponentDescription desc{four('a','u','m','i'),four('L','m','m','o'),four('L','b','m','s'),0,0};
    auto component=AudioComponentFindNext(nullptr,&desc);
    if(!component){std::cerr<<"Native AudioComponent discovery failed\n";return 1;}
    CFStringRef name=nullptr;
    if(AudioComponentCopyName(component,&name)!=noErr||!name)return 2;
    char label[512]{};bool named=CFStringGetCString(name,label,sizeof(label),kCFStringEncodingUTF8);CFRelease(name);
    if(!named)return 3;
    UInt32 version=0;if(AudioComponentGetVersion(component,&version)!=noErr)return 4;
    std::cout<<"Registered component: "<<label<<" | version "<<((version>>16)&255)<<"."<<((version>>8)&255)<<"."<<(version&255)<<"\n";
    if(version!=((5u<<8)|102u))return 5;
    for(int pass=0;pass<3;++pass)
    {
        AudioUnit au=nullptr;auto status=AudioComponentInstanceNew(component,&au);
        if(status!=noErr||!au){std::cerr<<"Instantiation: "<<status<<"\n";return 6;}
        auto finish=[&](int result){AudioUnitUninitialize(au);AudioComponentInstanceDispose(au);return result;};
        UInt32 size=0;Boolean writable=false;
        status=AudioUnitGetPropertyInfo(au,kAudioUnitProperty_MIDIOutputCallbackInfo,kAudioUnitScope_Global,0,&size,&writable);
        if(status!=noErr||size!=sizeof(CFArrayRef)){std::cerr<<"MIDI callback info: "<<status<<"\n";return finish(7);}
        CFArrayRef names=nullptr;size=sizeof(names);
        status=AudioUnitGetProperty(au,kAudioUnitProperty_MIDIOutputCallbackInfo,kAudioUnitScope_Global,0,&names,&size);
        if(status!=noErr||!names)return finish(8);
        const auto count=CFArrayGetCount(names);CFRelease(names);if(count<1)return finish(9);
        AUMIDIOutputCallbackStruct callback{midiOut,nullptr};
        status=AudioUnitSetProperty(au,kAudioUnitProperty_MIDIOutputCallback,kAudioUnitScope_Global,0,&callback,sizeof(callback));
        if(status!=noErr){std::cerr<<"MIDI callback setup: "<<status<<"\n";return finish(10);}
        status=AudioUnitInitialize(au);
        if(status!=noErr){std::cerr<<"AudioUnitInitialize: "<<status<<"\n";return finish(11);}
        if(AudioUnitUninitialize(au)!=noErr){AudioComponentInstanceDispose(au);return 12;}
        if(AudioComponentInstanceDispose(au)!=noErr)return 13;
        std::cout<<"Native instance "<<pass+1<<": MIDI output advertised and callback accepted\n";
    }
    return 0;
}
