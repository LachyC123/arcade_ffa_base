// Draws what Core/HwAir.h decides: smoke, sparks, drops, flashes, dust in the light, brass, chips, bullet holes and blood.
#pragma once
#include "HaldenBridge.h"
#include "Core/HwAir.h"

class AActor; class UInstancedStaticMeshComponent; class UMaterialInstanceDynamic; class UMaterialParameterCollection; class UPointLightComponent; class UPrimitiveComponent; class USceneCaptureComponent2D; class USceneComponent; class UTextureRenderTarget2D;

class FHaldenAir
{
public:
	/** ToSun: the way to the sun. Keep: things that must not be thrown away. */
	void Open(AActor* Owner, USceneComponent* Under, UMaterialParameterCollection* InShared, const FVector& ToSun, TArray<TObjectPtr<UObject>>& Keep);
	void Show(const hw::Air& A, const hw::Doors* Doors, const hw::Cam& Cam, const hw::Player& Me);
	/** Compares the sun's picture of the building with rays: a line in the log. */
	void Check(AActor* Owner);
	TFunction<void(UPrimitiveComponent*, const FVector&)> Light;
	int32 Missing = 0;

private:
	/** One mesh, many times. Only what has changed since the last picture is sent on. */
	struct FFlock
	{
		UInstancedStaticMeshComponent* C = nullptr; int32 N = 0, Wide = 0; TArray<FTransform> At, Was; TArray<float> Data, Had;
		void Clear(); void Send(); void Put(int32 i, const FVector& X, const FVector& Y, const FVector& Z, const FVector& P); float* Own(int32 i) { return Data.GetData() + i * Wide; }
	};
	UInstancedStaticMeshComponent* Make(AActor* Owner, USceneComponent* Under, const TCHAR* Name, const TCHAR* Mesh, const TCHAR* Material, int32 Order);
	void Flock(FFlock& F, UInstancedStaticMeshComponent* C, int32 N, int32 Wide);
	void SunLooks();
	FFlock Puffs, Flash, Motes, Holes, Stains, Brass, Large, Hulls, Wads, Chips; UPointLightComponent* Lamp = nullptr; USceneCaptureComponent2D* SunEye = nullptr; UTextureRenderTarget2D* SunSees = nullptr; UMaterialParameterCollection* Shared = nullptr; AActor* Of = nullptr; FVector Sun = FVector(0, 0, 1); int32 Pictures = 0;
};
