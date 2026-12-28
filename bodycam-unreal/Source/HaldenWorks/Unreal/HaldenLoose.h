// Shows what Core/HwLoose.h moves: cans, chairs and boxes, dropped guns and magazines, the glass in the windows, and the job cards on the floor.
#pragma once
#include "HaldenRifle.h"

class AActor; class UDynamicMeshComponent; class UInstancedStaticMeshComponent; class UMaterialInterface; class UPrimitiveComponent; class USceneComponent; class UStaticMesh; class UStaticMeshComponent;

class FHaldenLoose
{
public:
	std::unique_ptr<hw::Loose> Things; std::unique_ptr<hw::Papers> Papers; TFunction<void(UPrimitiveComponent*, const FVector&)> Light;
	/** Home, Long, Pump: where the parts of the pistol, of the rifle and of the shotgun sit. */
	void Open(AActor* InOwner, USceneComponent* InUnder, hw::Game& Game, const hw::Json& Shapes, const hw::V3* InHome, const Halden::FRifle* InLong, const Halden::FShotgun* InPump, TArray<TObjectPtr<UObject>>& Keep);
	/** Yours: the gun you let go of, the only one with a lamp on it, or -1. */
	void Show(int32 Yours);
	void Tell() const;
	double Worst = 0; // milliseconds the core has needed for one picture

private:
	struct FProp { hw::Thing* Of = nullptr; UStaticMeshComponent* C = nullptr; hw::V3 P; hw::Q4 Q; FVector Scale = FVector::OneVector; bool bMoved = false; }; TArray<FProp> Props;
	enum EKind : int32 { Pistol, PistolMag, Rifle, RifleMag, Shotgun, Shell }; struct FGun { int32 Id = -1; EKind Kind = Pistol; TArray<UStaticMeshComponent*> Bits; hw::V3 P; hw::Q4 Q; bool bUsed = false; }; TArray<FGun> Guns;
	UDynamicMeshComponent* Mesh(const TCHAR* Name, const TCHAR* Material, int32 Order); void Windows(); void Shards(); void Place(FGun& G, const hw::Thing& X);
	AActor* Owner = nullptr; USceneComponent* Under = nullptr; const hw::V3* Home = nullptr; const Halden::FRifle* Long = nullptr; const Halden::FShotgun* Pump = nullptr; UStaticMesh* Parts[6] = {}; UStaticMesh* Bits[Halden::FRifle::LYING] = {}; UStaticMesh* Taped = nullptr; UStaticMesh* Pumped[Halden::FShotgun::PARTS] = {}; UDynamicMeshComponent* Panes = nullptr; UDynamicMeshComponent* Rims = nullptr; UDynamicMeshComponent* Flying = nullptr; TArray<UDynamicMeshComponent*> Cards; UInstancedStaticMeshComponent* Webs = nullptr;
	TArray<FVector> Was; int32 Changed = -1, Stay = -1; uint32 Marked = 0; bool bFlew = false; int32 Broken = 0, Dropped = 0, Woken = 0;
};
