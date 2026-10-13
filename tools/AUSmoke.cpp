#include <AudioToolbox/AudioToolbox.h>
#include <CoreFoundation/CoreFoundation.h>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{
void check(OSStatus status, const char* operation)
{
    if (status != noErr)
    {
        std::fprintf(stderr, "%s failed: %d\n", operation, static_cast<int>(status));
        std::exit(1);
    }
}
OSStatus input(void*, AudioUnitRenderActionFlags*, const AudioTimeStamp* time,
               UInt32 bus, UInt32 count, AudioBufferList* buffers)
{
    for (UInt32 c = 0; c < buffers->mNumberBuffers; ++c)
        if (auto* data = static_cast<float*>(buffers->mBuffers[c].mData))
            for (UInt32 i = 0; i < count; ++i)
                data[i] = static_cast<float>(1.4 * std::sin((time->mSampleTime + i) * 0.05 * (1 + bus + c)));
    return noErr;
}
}

int main(int argc, char** argv)
{
    if (argc != 2) return 2;
    auto url = CFURLCreateFromFileSystemRepresentation(nullptr, reinterpret_cast<const UInt8*>(argv[1]),
                                                       static_cast<CFIndex>(std::strlen(argv[1])), true);
    auto bundle = CFBundleCreate(nullptr, url);
    CFRelease(url);
    if (!bundle || !CFBundleLoadExecutable(bundle))
    { std::fputs("Could not load the AU bundle\n", stderr); return 3; }
    auto factory = reinterpret_cast<AudioComponentFactoryFunction>(
        CFBundleGetFunctionPointerForName(bundle, CFSTR("DistMirrorAUFactory")));
    if (!factory) return 4;
    AudioComponentDescription description {kAudioUnitType_Effect, 'Dmir', 'VSil', 0, 0};
    auto component = AudioComponentRegister(&description, CFSTR("DistMirror test"), 0x100, factory);
    if (!component)
    {
        std::fputs("AudioComponentRegister failed (macOS service access may be sandboxed)\n", stderr);
        return 5;
    }
    for (UInt32 main : {1u, 2u})
        for (UInt32 output : {1u, 2u})
        {
            AudioUnit unit = nullptr;
            check(AudioComponentInstanceNew(component, &unit), "Instantiate");
            for (UInt32 bus : {0u, 1u})
            {
                const auto channels = bus == 0 ? main : output;
                const auto scope = bus == 1 ? kAudioUnitScope_Output : kAudioUnitScope_Input;
                AudioStreamBasicDescription format {48000, kAudioFormatLinearPCM,
                    static_cast<UInt32>(kAudioFormatFlagsNativeFloatPacked) | static_cast<UInt32>(kAudioFormatFlagIsNonInterleaved),
                    sizeof(float), 1, sizeof(float), channels, 32, 0};
                check(AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat, scope,
                      0, &format, sizeof(format)), "Set bus format");
            }
            AURenderCallbackStruct callback {input, nullptr};
            check(AudioUnitSetProperty(unit, kAudioUnitProperty_SetRenderCallback,
                  kAudioUnitScope_Input, 0, &callback, sizeof(callback)), "Set input callback");
            check(AudioUnitInitialize(unit), "Initialize");
            UInt32 size = 0;
            check(AudioUnitGetPropertyInfo(unit, kAudioUnitProperty_ParameterList, kAudioUnitScope_Global,
                  0, &size, nullptr), "Parameter list");
            std::array<AudioUnitParameterID, 6> ids {};
            if (size != sizeof(ids))
            {
                std::fputs("Expected six AU parameters\n", stderr);
                return 6;
            }
            check(AudioUnitGetProperty(unit, kAudioUnitProperty_ParameterList, kAudioUnitScope_Global,
                  0, ids.data(), &size), "Read parameter IDs");
            AudioUnitParameterID modeId = 0;
            bool foundMode = false;
            for (auto id : ids)
            {
                AudioUnitParameterInfo info {};
                UInt32 infoSize = sizeof(info);
                check(AudioUnitGetProperty(unit, kAudioUnitProperty_ParameterInfo, kAudioUnitScope_Global,
                      id, &info, &infoSize), "Read parameter info");
                if (std::strcmp(info.name, "Mode") == 0)
                {
                    modeId = id;
                    foundMode = true;
                    if (info.defaultValue != 0) return 6;
                }
                if ((info.flags & kAudioUnitParameterFlag_CFNameRelease) && info.cfNameString)
                    CFRelease(info.cfNameString);
            }
            if (!foundMode) return 6;
            std::array<std::array<float, 128>, 2> samples {};
            struct Buffers { UInt32 count; AudioBuffer buffers[2]; } buffers {output, {}};
            for (UInt32 c = 0; c < output; ++c)
                buffers.buffers[c] = {1, sizeof(samples[c]), samples[c].data()};
            double energy = 0;
            for (int block = 0; block < 32; ++block)
            {
                if (block == 16)
                    check(AudioUnitSetParameter(unit, modeId, kAudioUnitScope_Global, 0, 1, 0), "Select Repeat");
                AudioTimeStamp time {};
                time.mSampleTime = block * 128;
                time.mFlags = kAudioTimeStampSampleTimeValid;
                AudioUnitRenderActionFlags flags = 0;
                check(AudioUnitRender(unit, &flags, &time, 0, 128,
                      reinterpret_cast<AudioBufferList*>(&buffers)), "Render");
                for (UInt32 c = 0; c < output; ++c)
                    for (float sample : samples[c])
                    {
                        if (!std::isfinite(sample)) return 7;
                        if (block >= 16 && std::abs(sample) > 0.501188f) return 9;
                        energy += sample * sample;
                    }
            }
            if (energy < 1.0) return 8;
            check(AudioUnitUninitialize(unit), "Uninitialize");
            check(AudioComponentInstanceDispose(unit), "Dispose");
        }
    std::puts("AU loaded and rendered all 4 mono/stereo layouts without sidechain");
    CFRelease(bundle);
}
