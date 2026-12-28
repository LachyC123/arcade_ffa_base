// What Unreal sees of the game: a mode, somebody at the keyboard, and one director who runs the core and shows what it says.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "HaldenMode.generated.h"

class UCameraComponent; class UPoseableMeshComponent; class USpotLightComponent; class UMaterialInstanceDynamic; class UStaticMeshComponent; class UMaterialParameterCollection; class UDecalComponent; class UHaldenSound;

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
	/** Console: HaldenWatch plays a match without you touching anything, and photographs it. */
	UFUNCTION(Exec) void HaldenWatch();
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
	void StartTour(bool bQuitAfter); void StartWatch(bool bQuitAfter);
	bool bPicture = true, bGauge = false; float Real = 1.f, Frames = 0.f;

private:
	struct FInside; TSharedPtr<FInside> In; // the core, kept out of this header

	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<UPoseableMeshComponent> Arms;
	UPROPERTY() TObjectPtr<USpotLightComponent> Torch;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Gun;   // body, slide, hammer, trigger, magazine, round, light, the magazine in your hand, a stuck case
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Rifle; // its parts in the order of Halden::FRifle, then the magazine in your hand
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Cuffs; // the knitted end of each glove, inside the sleeve: hw::cuff
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Shotgun; // in the order of Halden::FShotgun, then the shell in your hand
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Leaves; // one for each door
	UPROPERTY() TObjectPtr<UMaterialParameterCollection> Shared;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Glass; // of the weapon light
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> RifleGlass; // of the one taped to the rifle
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> ShotgunGlass; // of the one under its muzzle
	UPROPERTY() TArray<TObjectPtr<UObject>> Keep; // clothes, models and pictures that must be there the moment they are needed
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Bomb; // box, what is wired to it, its lamp
	UPROPERTY() TArray<TObjectPtr<UDecalComponent>> Marks; // A and B on the floor
	UPROPERTY() TObjectPtr<UHaldenSound> Speaker;

	UStaticMeshComponent* Piece(const TCHAR* Name, const TCHAR* Path, bool bShadow);
	void Show(float Dt); void Lens(float Dt); void Listen(float Dt); void Tour(float Dt); void Watch(float Dt); void Faces();
	void Turn(int32 Page); void Press(int32 Button); void Scene(); void Title(float Dt);
};
