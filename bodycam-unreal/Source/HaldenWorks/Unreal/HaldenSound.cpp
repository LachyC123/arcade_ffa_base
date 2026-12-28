#include "HaldenSound.h"
#include "HaldenBridge.h"
#include "HAL/PlatformMath.h"
#include "Misc/FileHelper.h"

UHaldenSound::UHaldenSound(const FObjectInitializer& Make) : Super(Make) { NumChannels = 2; PreferredBufferLength = 1024; bAllowSpatialization = false; bIsUISound = true; bAutoActivate = false; bAutoDestroy = false; }
bool UHaldenSound::Init(int32& SampleRate) { NumChannels = 2; SampleRate = 48000; return From.IsValid(); }
int32 UHaldenSound::OnGenerateAudio(float* Out, int32 Count) { const TSharedPtr<hw::Sound, ESPMode::ThreadSafe> S = From; if (S) S->desk.render(Out, Count / 2); else FMemory::Memzero(Out, Count * sizeof(float)); return Count; }
bool UHaldenSound::Save(const FString& Path, const TArray<float>& X, int32 Rate)
{
	TArray<uint8> F; const uint32 N = uint32(X.Num()) * 2; auto Tag = [&](const char* T) { F.Append(reinterpret_cast<const uint8*>(T), 4); }; auto U4 = [&](uint32 V) { F.Append(reinterpret_cast<const uint8*>(&V), 4); }; auto U2 = [&](uint16 V) { F.Append(reinterpret_cast<const uint8*>(&V), 2); };
	F.Reserve(int32(N) + 44); Tag("RIFF"); U4(N + 36); Tag("WAVE"); Tag("fmt "); U4(16); U2(1); U2(2); U4(uint32(Rate)); U4(uint32(Rate) * 4); U2(4); U2(16); Tag("data"); U4(N); for (float V : X) U2(uint16(int16(FMath::RoundToInt32(FMath::Clamp(V, -1.f, 1.f) * 32767.f)))); return FFileHelper::SaveArrayToFile(F, *Path);
}
