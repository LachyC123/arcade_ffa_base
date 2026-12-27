// Everybody in the building as Unreal draws them: a skinned mesh for each, the pistol, the rifle or the shotgun in its parts, the cloth of their side, and what you can see of yourself.
#pragma once
#include "HaldenBody.h"
#include "HaldenRifle.h"

class UMaterialInstanceDynamic; class UMaterialInterface; class USkeletalMesh; class UStaticMesh; class UStaticMeshComponent; class USceneComponent; class USpotLightComponent;

class FHaldenCrew
{
public:
	/** Reads everything they can wear while the level starts, so that nobody stutters into the room later. `Keep` holds it for the garbage collector. */
	void Open(AActor* InOwner, USceneComponent* InUnder, const hw::V3* InHome, const Halden::FRifle* InLong, const Halden::FShotgun* InPump, TArray<TObjectPtr<UObject>>& Keep);
	struct FWho { hw::Body* Body; bool bCamo; };
	/** One frame: these people and nobody else. Your own body is one of them, `Me`, when it is to be seen or to throw a shadow. */
	void Show(const TArray<FWho>& All, hw::Fallen* Me, const FVector& Eye, bool bStoop);
	/** A wound on somebody's clothes: where at rest (metres in Unreal's axes, w how wide), and which way it runs down (w how far). */
	void Wound(const hw::Body* Of, int32 Slot, const FVector4& At, const FVector4& Runs);
	/** Told about every piece that is on screen and where it is. */
	TFunction<void(UPrimitiveComponent*, const FVector&)> Light; int32 Missing = 0;

	/** While this is on, every joint of everybody is measured as the engine draws it. Tell writes down what came of it. */
	bool bMeasure = false; void Tell() const;

private:
	struct FLook
	{
		const hw::Body* Who = nullptr; int32 Id = 0; FString Nick; bool bCamo = false, bUsed = false, bOn = true; FHaldenBody Pose; UPoseableMeshComponent* Mesh = nullptr; TArray<UStaticMeshComponent*> Gun, Rifle, Shotgun; TArray<UMaterialInstanceDynamic*> Skins; UStaticMeshComponent* Lamp = nullptr; UMaterialInstanceDynamic* Glass[3] = {}; // the light under the pistol, and the glass of that one and of those on the rifle and the shotgun
		FVector4 At[6], Runs[6];
	};
	AActor* Owner = nullptr; USceneComponent* Under = nullptr; const hw::V3* Home = nullptr; TMap<FString, USkeletalMesh*> Models; const Halden::FRifle* Long = nullptr; const Halden::FShotgun* Pump = nullptr; UStaticMesh* LampMesh = nullptr; TArray<USpotLightComponent*> Beams; FVector Lens = FVector::ZeroVector; void Shine(const TArray<FWho>& All); UStaticMesh* Parts[5] = {}; UStaticMesh* LongParts[Halden::FRifle::PARTS] = {}; UStaticMesh* PumpParts[Halden::FShotgun::PARTS] = {}; TArray<TUniquePtr<FLook>> Looks; TUniquePtr<FLook> Own, Shade; // Shade is never seen itself, only its shadow
	UMaterialInterface* Cloth(const FString& Slot, bool bCamo) const; TUniquePtr<FLook> Make(const FString& Nick, bool bCamo, hw::Rig& Rig, bool bGun); void Dress(FLook& L, bool bCamo); void Place(FLook& L, hw::Body& B, bool bGun); UStaticMeshComponent* Piece(UStaticMesh* Of); static void Hide(FLook& L);
	int64 Seen[2] = {}; double Worst[2] = {}; FString Of[2]; // standing, down
};
