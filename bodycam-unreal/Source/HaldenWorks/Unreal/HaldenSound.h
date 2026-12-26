// Hands what the mixing desk of the core makes to the sound card.
#pragma once
#include "CoreMinimal.h"
#include "Components/SynthComponent.h"
#include "HaldenSound.generated.h"

namespace hw { class Sound; }

UCLASS(ClassGroup = Synth)
class UHaldenSound : public USynthComponent
{
	GENERATED_BODY()
public:
	UHaldenSound(const FObjectInitializer& Make);
	/** Kept alive here as long as the sound card may still ask for more. */
	TSharedPtr<hw::Sound, ESPMode::ThreadSafe> From;
	static bool Save(const FString& Path, const TArray<float>& Stereo, int32 Rate);
protected:
	virtual bool Init(int32& SampleRate) override;
	virtual int32 OnGenerateAudio(float* Out, int32 Count) override;
};
