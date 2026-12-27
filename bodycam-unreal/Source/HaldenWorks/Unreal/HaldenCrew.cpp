#include "HaldenCrew.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureLightProfile.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"

DEFINE_LOG_CATEGORY_STATIC(LogHaldenCrew, Log, All);

static const TCHAR* const PEOPLE[4] = { TEXT("Officer"), TEXT("Soldier1"), TEXT("Soldier2"), TEXT("Soldier3") };
static const TCHAR* const PIECES[5] = { TEXT("Body"), TEXT("Slide"), TEXT("Hammer"), TEXT("Trigger"), TEXT("Mag") };
static const TCHAR* const WOUNDS[2][6] = { { TEXT("W0"), TEXT("W1"), TEXT("W2"), TEXT("W3"), TEXT("W4"), TEXT("W5") }, { TEXT("F0"), TEXT("F1"), TEXT("F2"), TEXT("F3"), TEXT("F4"), TEXT("F5") } };
static const FVector4 NOWHERE(0, 0, -100, 0), DOWNWARD(0, 0, -1, 1);

/** Slots are called M_Soldier1_body. Black cloth for the blue tape, camouflage for the red; heads and visors come in one kind. */
UMaterialInterface* FHaldenCrew::Cloth(const FString& Slot, bool bCamo) const
{
	const FString Name = Slot.StartsWith(TEXT("M_")) ? Slot.RightChop(2) : Slot;
	for (const TCHAR* End : { bCamo ? TEXT("_camo") : TEXT("_black"), TEXT(""), TEXT("_black") }) { const FString N = TEXT("MI_K_") + Name + End; if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Halden/Mat/%s.%s"), *N, *N), nullptr, LOAD_NoWarn | LOAD_Quiet)) return M; }
	return nullptr;
}

void FHaldenCrew::Open(AActor* InOwner, USceneComponent* InUnder, const hw::V3* InHome, const Halden::FRifle* InLong, const Halden::FShotgun* InPump, TArray<TObjectPtr<UObject>>& Keep)
{
	Owner = InOwner; Under = InUnder; Home = InHome; Long = InLong; Pump = InPump; Missing = 0;
	for (const TCHAR* Nick : PEOPLE)
	{
		USkeletalMesh* M = LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/Halden/People/SK_%s.SK_%s"), Nick, Nick)); if (!M) { Missing++; UE_LOG(LogHaldenCrew, Error, TEXT("Missing SK_%s: run the setup again, with people"), Nick); continue; }
		Models.Add(Nick, M); Keep.Add(M); for (const FSkeletalMaterial& S : M->GetMaterials()) for (bool bCamo : { false, true }) { if (UMaterialInterface* C = Cloth(S.MaterialSlotName.ToString(), bCamo)) Keep.AddUnique(C); else { Missing++; UE_LOG(LogHaldenCrew, Error, TEXT("No cloth for %s"), *S.MaterialSlotName.ToString()); } }
	}
	for (int32 i = 0; i < 5; i++) { Parts[i] = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Halden/Gun/SM_Pistol_%s.SM_Pistol_%s"), PIECES[i], PIECES[i])); if (Parts[i]) Keep.Add(Parts[i]); }
	for (int32 i = 0; i < Halden::FRifle::PARTS; i++) { LongParts[i] = LoadObject<UStaticMesh>(nullptr, *Halden::FRifle::Path(i)); if (LongParts[i]) Keep.Add(LongParts[i]); else { Missing++; UE_LOG(LogHaldenCrew, Error, TEXT("Missing %s: run the setup again, with pictures, materials and gun"), *Halden::FRifle::Path(i)); } }
	for (int32 i = 0; i < Halden::FShotgun::PARTS; i++) { PumpParts[i] = LoadObject<UStaticMesh>(nullptr, *Halden::FShotgun::Path(i)); if (PumpParts[i]) Keep.AddUnique(PumpParts[i]); else { Missing++; UE_LOG(LogHaldenCrew, Error, TEXT("Missing %s: run the setup again, with pictures, materials and gun"), *Halden::FShotgun::Path(i)); } }
	LampMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Halden/Gun/SM_WeaponLight.SM_WeaponLight")); if (LampMesh) Keep.Add(LampMesh); UTextureLightProfile* Beam = LoadObject<UTextureLightProfile>(nullptr, TEXT("/Game/Halden/Light/Torch.Torch")); const bool bBeam = Beam && Beam->TextureMultiplier > 0.f;
	for (int32 i = 0; i < 3; i++) // the lights under their guns: the nearest three shine, each stopped by walls and people like yours
	{
		USpotLightComponent* S = NewObject<USpotLightComponent>(Owner); S->SetMobility(EComponentMobility::Movable); S->SetupAttachment(Under); S->IntensityUnits = ELightUnits::Candelas; S->Intensity = 62.f; S->AttenuationRadius = 2600.f; S->OuterConeAngle = 26.36f; S->InnerConeAngle = 11.86f; S->SourceRadius = 0.9f; S->LightColor = FColor(0xf2, 0xf6, 0xff); S->bUseInverseSquaredFalloff = true; S->SetVisibility(false); S->RegisterComponent(); Owner->AddInstanceComponent(S);
		if (bBeam) { S->SetIESTexture(Beam); S->SetIntensity(62.f / Beam->TextureMultiplier); } Beams.Add(S);
	}
}
void FHaldenCrew::Shine(const TArray<FWho>& All)
{
	struct FLit { double D; hw::Body* B; }; TArray<FLit> Lit; for (const FWho& W : All) if (W.Body->torchOn() && W.Body->armed && !W.Body->down) if (const double D = FVector::Dist(Lens, Halden::Spot(W.Body->lampAt())); D < 4000.0) Lit.Add({ D, W.Body });
	Lit.Sort([](const FLit& A, const FLit& B) { return A.D < B.D; });
	for (int32 i = 0; i < Beams.Num(); i++) { const bool bOn = i < Lit.Num(); if (Beams[i]->IsVisible() != bOn) Beams[i]->SetVisibility(bOn); if (bOn) { const hw::V3 To = hw::Q4::rot(Lit[i].B->gunM) * hw::V3(1, 0, 0); Beams[i]->SetWorldLocationAndRotation(Halden::Spot(Lit[i].B->lampAt() + To * 0.012), FRotationMatrix::MakeFromX(Halden::Way(To)).ToQuat()); } }
}

void FHaldenCrew::Dress(FLook& L, bool bCamo)
{
	L.bCamo = bCamo; L.Skins.Reset(); const TArray<FSkeletalMaterial>& Slots = Models[L.Nick]->GetMaterials();
	for (int32 i = 0; i < Slots.Num(); i++) if (UMaterialInterface* C = Cloth(Slots[i].MaterialSlotName.ToString(), bCamo)) if (UMaterialInstanceDynamic* D = L.Mesh->CreateDynamicMaterialInstance(i, C)) L.Skins.Add(D);
}

TUniquePtr<FHaldenCrew::FLook> FHaldenCrew::Make(const FString& Nick, bool bCamo, hw::Rig& Rig, bool bGun)
{
	USkeletalMesh** M = Models.Find(Nick); if (!M) return nullptr; TUniquePtr<FLook> L = MakeUnique<FLook>(); L->Nick = Nick; for (int32 k = 0; k < 6; k++) { L->At[k] = NOWHERE; L->Runs[k] = DOWNWARD; }
	UPoseableMeshComponent* C = NewObject<UPoseableMeshComponent>(Owner); C->SetupAttachment(Under); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetBoundsScale(2.f); C->SetSkinnedAssetAndUpdate(*M); C->RegisterComponent(); Owner->AddInstanceComponent(C); L->Mesh = C; L->Pose.Bind(C, Rig); Dress(*L, bCamo);
	if (L->Pose.Off > 1.0) UE_LOG(LogHaldenCrew, Error, TEXT("%s came in turned or scaled wrongly: a joint is %.1f cm from its place"), *Nick, L->Pose.Off); if (L->Pose.Unknown) UE_LOG(LogHaldenCrew, Warning, TEXT("%s has %d bones the core does not know"), *Nick, L->Pose.Unknown);
	if (bGun) for (UStaticMesh* P : Parts) L->Gun.Add(Piece(P));
	return L;
}
UStaticMeshComponent* FHaldenCrew::Piece(UStaticMesh* Of)
{
	UStaticMeshComponent* G = NewObject<UStaticMeshComponent>(Owner); G->SetMobility(EComponentMobility::Movable); G->SetupAttachment(Under); G->SetCollisionEnabled(ECollisionEnabled::NoCollision); G->SetStaticMesh(Of); G->SetBoundsScale(2.f); G->bAffectDynamicIndirectLighting = false; G->RegisterComponent(); Owner->AddInstanceComponent(G); return G;
}

void FHaldenCrew::Hide(FLook& L) { if (!L.bOn) return; L.bOn = false; L.Mesh->SetVisibility(false); for (const auto* Set : { &L.Gun, &L.Rifle, &L.Shotgun }) for (UStaticMeshComponent* G : *Set) G->SetVisibility(false); if (L.Lamp) L.Lamp->SetVisibility(false); }

void FHaldenCrew::Place(FLook& L, hw::Body& B, bool bGun)
{
	const FVector At = Halden::Spot(B.pos); if (!L.bOn) { L.bOn = true; L.Mesh->SetVisibility(true); } { const bool bFlat = B.down; const FVector Middle = Halden::Spot(B.rig.spine1->at()); const float Wide = bFlat ? 5.f : 2.5f; if (L.Mesh->BoundsScale != Wide) L.Mesh->SetBoundsScale(Wide); L.Pose.Pose(B.rig, Middle); /* somebody lying down reaches a metre to every side of their chest */ } if (bMeasure) { FString Where; const double By = L.Pose.Stretch(Where); const int32 k = B.down ? 1 : 0; Seen[k]++; if (By > Worst[k]) { Worst[k] = By; Of[k] = L.Nick + TEXT(" ") + Where; } } if (Light) Light(L.Mesh, At + FVector(0, 0, 100));
	if (!L.Gun.Num()) return; const bool bHeld = bGun && B.armed && B.gunSeen, bShown = bHeld && !B.arm, bBack = bGun && (B.slung || B.slingK > 0.0), bLong = (bHeld && B.arm == hw::RIFLE) || (bBack && B.big == hw::RIFLE), bPump = (bHeld && B.arm == hw::SHOTGUN) || (bBack && B.big == hw::SHOTGUN); const hw::Pistol& W = B.gun; const hw::V3 Across(0, 0, 1);
	const hw::M4 Bits[5] = { hw::M4::comp(Home[0], hw::Q4()), hw::M4::comp(Home[1] + hw::V3(-W.back(), 0, 0), hw::Q4()), hw::M4::comp(Home[2], hw::Q4::axis(Across, W.hammer())), hw::M4::comp(Home[3], hw::Q4::axis(Across, W.trigger())), hw::M4::comp(Home[4], hw::Q4()) };
	for (int32 i = 0; i < L.Gun.Num(); i++) { const bool bSee = bShown && (i != 4 || W.mag); L.Gun[i]->SetVisibility(bSee); if (bSee) { L.Gun[i]->SetWorldTransform(Halden::Set(B.gunM * Bits[i])); if (Light) Light(L.Gun[i], At + FVector(0, 0, 120)); } }
	const bool bThem = !B.own; if (bThem && bShown && !L.Lamp && LampMesh) { L.Lamp = Piece(LampMesh); L.Lamp->SetCastShadow(false); L.Glass[0] = L.Lamp->CreateDynamicMaterialInstance(1); } if (L.Lamp) { L.Lamp->SetVisibility(bShown); if (bShown) { L.Lamp->SetWorldTransform(Halden::Set(B.gunM)); if (Light) Light(L.Lamp, At + FVector(0, 0, 120)); } }
	if (bLong && !L.Rifle.Num()) { for (UStaticMesh* P : LongParts) L.Rifle.Add(Piece(P)); L.Rifle[Halden::FRifle::Light]->SetCastShadow(false); L.Glass[1] = L.Rifle[Halden::FRifle::Light]->CreateDynamicMaterialInstance(1); } // few ever carry one
	if (bPump && !L.Shotgun.Num()) { for (UStaticMesh* P : PumpParts) L.Shotgun.Add(Piece(P)); L.Shotgun[Halden::FShotgun::Light]->SetCastShadow(false); L.Glass[2] = L.Shotgun[Halden::FShotgun::Light]->CreateDynamicMaterialInstance(1); L.Shotgun.Add(Piece(PumpParts[Halden::FShotgun::Round])); } // and the shell in the hand
	if (bThem && bHeld) { float Glow = 0.f; if (B.torchOn()) { const FVector To = Lens - Halden::Spot(B.lampAt()); const double Into = FVector::DotProduct(To.GetSafeNormal(), Halden::Way(hw::Q4::rot(B.gunM) * hw::V3(1, 0, 0))); Glow = float(1250.0 + 30000.0 * FMath::Pow(FMath::Max(Into, 0.0), 40.0)); } for (UMaterialInstanceDynamic* G : L.Glass) if (G) G->SetScalarParameterValue(TEXT("Glow"), Glow); } // whoever looks into one is dazzled
	for (int32 i = 0; i < L.Rifle.Num(); i++) { hw::M4 To; const bool bSee = Long->At(i, B.rfl, To) && bLong && (bThem || i != Halden::FRifle::Light); L.Rifle[i]->SetVisibility(bSee); if (bSee) { L.Rifle[i]->SetWorldTransform(Halden::Set((bBack ? B.longM : B.gunM) * To)); if (Light) Light(L.Rifle[i], At + FVector(0, 0, 120)); } }
	for (int32 i = 0; i < L.Shotgun.Num(); i++) { const bool bSpare = i == Halden::FShotgun::PARTS; hw::M4 To; const bool bSee = (bSpare ? B.shell && bHeld : Pump->At(i, B.sg, To)) && bPump && (bThem || i != Halden::FShotgun::Light); L.Shotgun[i]->SetVisibility(bSee); if (bSee) { L.Shotgun[i]->SetWorldTransform(Halden::Set(bSpare ? B.shellM : (bBack ? B.longM : B.gunM) * To)); if (Light) Light(L.Shotgun[i], At + FVector(0, 0, 120)); } }
}

void FHaldenCrew::Show(const TArray<FWho>& All, hw::Fallen* Me, const FVector& Eye, bool bStoop)
{
	Lens = Eye;
	for (TUniquePtr<FLook>& L : Looks) L->bUsed = false; TArray<FLook*> Has; Has.SetNumZeroed(All.Num());
	auto Start = [this](FLook& L, const FWho& W) { L.Who = W.Body; L.Id = W.Body->id; if (L.bCamo != W.bCamo) Dress(L, W.bCamo); for (int32 k = 0; k < 6; k++) { L.At[k] = NOWHERE; L.Runs[k] = DOWNWARD; for (UMaterialInstanceDynamic* S : L.Skins) { S->SetVectorParameterValue(WOUNDS[0][k], FLinearColor(NOWHERE)); S->SetVectorParameterValue(WOUNDS[1][k], FLinearColor(DOWNWARD)); } } };
	// Whoever was there a moment ago keeps their clothes, with everything that has happened to them.
	for (int32 i = 0; i < All.Num(); i++) { const FString Nick = UTF8_TO_TCHAR(All[i].Body->nick.c_str()); for (TUniquePtr<FLook>& L : Looks) if (!L->bUsed && L->Who == All[i].Body && L->Id == All[i].Body->id && L->Nick == Nick && L->bCamo == All[i].bCamo) { Has[i] = L.Get(); L->bUsed = true; break; } }
	for (int32 i = 0; i < All.Num(); i++)
	{
		if (Has[i]) continue; const FString Nick = UTF8_TO_TCHAR(All[i].Body->nick.c_str());
		for (int32 Try = 0; Try < 2 && !Has[i]; Try++) for (TUniquePtr<FLook>& L : Looks) if (!L->bUsed && L->Nick == Nick && (Try || L->bCamo == All[i].bCamo)) { Has[i] = L.Get(); break; }
		if (!Has[i]) { TUniquePtr<FLook> New = Make(Nick, All[i].bCamo, All[i].Body->rig, true); if (!New) continue; Has[i] = New.Get(); Looks.Add(MoveTemp(New)); }
		Has[i]->bUsed = true; Start(*Has[i], All[i]);
	}
	for (int32 i = 0; i < All.Num(); i++) if (Has[i]) Place(*Has[i], *All[i].Body, true); for (TUniquePtr<FLook>& L : Looks) if (!L->bUsed) { Hide(*L); L->Who = nullptr; } Shine(All);

	if (!Me) { if (Own) Hide(*Own); if (Shade) Hide(*Shade); return; }
	if (!Own)
	{
		const FString Nick = UTF8_TO_TCHAR(Me->nick.c_str()); Own = Make(Nick, false, Me->rig, false); Shade = Make(Nick, false, Me->rig, true); if (!Own || !Shade) { Own.Reset(); Shade.Reset(); return; }
		Own->Pose.Leave(TEXT("Spine1")); Own->Mesh->SetCastShadow(false); Own->Mesh->bAffectDynamicIndirectLighting = false; // from the chest down, for anyone who looks down; the arms in front of the lens are drawn on their own
	}
	// Up and about, the whole of you is only there as a shadow. On the floor it is a body like any other.
	const bool bUp = Me->visible && Me->veiled, bDown = Me->visible && !Me->veiled; if (bUp && !bStoop) Place(*Own, *Me, false); else Hide(*Own); /* bent over somebody, the lens hangs where your own knees are drawn */ if (!bUp && !bDown) { Hide(*Shade); return; }
	if (Shade->Mesh->bHiddenInGame != bUp) { Shade->Mesh->SetCastHiddenShadow(bUp); Shade->Mesh->SetHiddenInGame(bUp); for (const auto* Set : { &Shade->Gun, &Shade->Rifle, &Shade->Shotgun }) for (UStaticMeshComponent* G : *Set) { G->SetCastHiddenShadow(bUp); G->SetHiddenInGame(bUp); } Shade->Mesh->SetAffectDynamicIndirectLighting(!bUp); Shade->Pose.Whole(); if (bUp) { Shade->Pose.Leave(TEXT("L_Clavicle")); Shade->Pose.Leave(TEXT("R_Clavicle")); } } // the arms in front of the lens throw their own shadow; a second pair around them would only darken them
	if (Shade->Who != Me) Start(*Shade, { Me, false }); Place(*Shade, *Me, bDown);
}

void FHaldenCrew::Wound(const hw::Body* Of, int32 Slot, const FVector4& At, const FVector4& Runs)
{
	auto On = [&](FLook* L) { if (!L || L->Who != Of || Slot < 0 || Slot > 5 || (L->At[Slot] == At && L->Runs[Slot] == Runs)) return; L->At[Slot] = At; L->Runs[Slot] = Runs; for (UMaterialInstanceDynamic* S : L->Skins) { S->SetVectorParameterValue(WOUNDS[0][Slot], FLinearColor(At)); S->SetVectorParameterValue(WOUNDS[1][Slot], FLinearColor(Runs)); } };
	for (TUniquePtr<FLook>& L : Looks) On(L.Get()); On(Shade.Get());
}

void FHaldenCrew::Tell() const { for (int32 k = 0; k < 2; k++) UE_LOG(LogHaldenCrew, Display, TEXT("Joints, %s: %lld bodies measured, the furthest out of place by %.2f cm (%s)"), k ? TEXT("down") : TEXT("standing"), Seen[k], Worst[k], *Of[k]); }
