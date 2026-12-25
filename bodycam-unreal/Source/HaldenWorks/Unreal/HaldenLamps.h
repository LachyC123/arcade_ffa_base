// Shows what Core/HwHang.h swings: the big lamps in the hall. One of them still burns, and its light swings with it until somebody shoots it out.
// It also holds the tubes in the corridor, so that how much light they give can be turned up and down while the game runs.
#pragma once
#include "HaldenBridge.h"
#include "Core/HwAir.h"
#include "Core/HwHang.h"

class AActor; class UPrimitiveComponent; class URectLightComponent; class USceneComponent; class USpotLightComponent; class UStaticMeshComponent;

class FHaldenLamps
{
public:
	hw::Hanging Hung; TFunction<void(UPrimitiveComponent*, const FVector&)> Light;
	void Open(AActor* Owner, USceneComponent* Under, TArray<TObjectPtr<UObject>>& Keep);
	/** A bullet that has met something solid. */
	void Struck(const hw::Hit& H, const hw::V3& D, hw::Game& G);
	void Show(float Dt, const hw::Air& Fx, bool bBaked);

private:
	struct FOne { UStaticMeshComponent* C = nullptr; FVector Away = FVector::ZeroVector, Scale = FVector::OneVector; FQuat Turn = FQuat::Identity; }; TArray<FOne> Ones;
	struct FTube { URectLightComponent* C = nullptr; float Own = 0.f, Phase = 0.f; bool bSick = false; }; TArray<FTube> Tubes;
	USpotLightComponent* Burning = nullptr; UStaticMeshComponent* Bulb = nullptr; int32 Lit = -1; double Clock = 0; hw::V3 Last;
};
