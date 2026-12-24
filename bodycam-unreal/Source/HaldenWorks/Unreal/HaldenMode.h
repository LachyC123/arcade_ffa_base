// What Unreal sees of the game: a mode, somebody at the keyboard, and one director who runs the core and shows what it says.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "HaldenMode.generated.h"

class UCameraComponent; class UPoseableMeshComponent; class USpotLightComponent; class UMaterialInstanceDynamic; class UStaticMeshComponent; class UMaterialParameterCollection;

UCLASS()
class AHaldenMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	AHaldenMode();
	virtual void StartPlay() override;
};

UCLASS()
class AHaldenController : public APlayerController
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;
	/** Console: HaldenPicture 0 shows Unreal's own clean picture, 1 the body camera. */
	UFUNCTION(Exec) void HaldenPicture(int32 On);
	/** Console: HaldenReal 0 is the web game's camera, 1 adds what real footage has on top (noise that settles, slow white balance, burnt windows, greasy glass, shutter). */
	UFUNCTION(Exec) void HaldenReal(float Much);
	/** Console: HaldenFrames 30 records 30 pictures a second like a real body camera, 0 every one the computer draws. */
	UFUNCTION(Exec) void HaldenFrames(float PerSecond);
	/** Console: HaldenLight 0 is light worked out live (Lumen), 1 is the light the web game was baked with. */
	UFUNCTION(Exec) void HaldenLight(int32 Baked);
	/** Console: HaldenAt 1 -3 0 stands you at x 1, y -3 (metres on the plan), facing 0 degrees (north; 90 is west). */
	UFUNCTION(Exec) void HaldenAt(float X, float Y, float Facing);
	UFUNCTION(Exec) void HaldenTour();
};

UCLASS()
class AHaldenDirector : public AActor
{
	GENERATED_BODY()
public:
	AHaldenDirector();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Why) override;
	virtual void Tick(float Dt) override;
	void StandAt(double X, double Y, double FacingDeg, double PitchDeg = 0.0);
	void Light(bool bBaked);
	void StartTour(bool bQuitAfter);
	bool bPicture = true, bGauge = false; float Real = 1.f, Frames = 0.f;

private:
	struct FInside; TSharedPtr<FInside> In; // the core, kept out of this header

	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<UPoseableMeshComponent> Arms;
	UPROPERTY() TObjectPtr<USpotLightComponent> Torch;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Gun;   // body, slide, hammer, trigger, magazine, round, light, the magazine in your hand, a stuck case
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Leaves; // one for each door
	UPROPERTY() TObjectPtr<UMaterialParameterCollection> Shared;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Glass; // of the weapon light

	UStaticMeshComponent* Piece(const TCHAR* Name, const TCHAR* Path, bool bShadow);
	void Show(float Dt); void Lens(float Dt); void Tour(float Dt);
};
