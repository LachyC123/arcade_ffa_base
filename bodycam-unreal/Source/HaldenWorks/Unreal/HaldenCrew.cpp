#include "HaldenCrew.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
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

void FHaldenCrew::Open(AActor* InOwner, USceneComponent* InUnder, const hw::V3* InHome, const Halden::FRifle* InLong, TArray<TObjectPtr<UObject>>& Keep)
{
	Owner = InOwner; Under = InUnder; Home = InHome; Long = InLong; Missing = 0;
	for (const TCHAR* Nick : PEOPLE)
	{
		USkeletalMesh* M = LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/Halden/People/SK_%s.SK_%s"), Nick, Nick)); if (!M) { Missing++; UE_LOG(LogHaldenCrew, Error, TEXT("Missing SK_%s: run the setup again, with people"), Nick); continue; }
		Models.Add(Nick, M); Keep.Add(M); for (const FSkeletalMaterial& S : M->GetMaterials()) for (bool bCamo : { false, true }) { if (UMaterialInterface* C = Cloth(S.MaterialSlotName.ToString(), bCamo)) Keep.AddUnique(C); else { Missing++; UE_LOG(LogHaldenCrew, Error, TEXT("No cloth for %s"), *S.MaterialSlotName.ToString()); } }
	}
	for (int32 i = 0; i < 5; i++) { Parts[i] = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Halden/Gun/SM_Pistol_%s.SM_Pistol_%s"), PIECES[i], PIECES[i])); if (Parts[i]) Keep.Add(Parts[i]); }
	for (int32 i = 0; i < Halden::FRifle::PARTS; i++) { LongParts[i] = LoadObject<UStaticMesh>(nullptr, *Halden::FRifle::Path(i)); if (LongParts[i]) Keep.Add(LongParts[i]); else { Missing++; UE_LOG(LogHaldenCrew, Error, TEXT("Missing %s: run the setup again, with pictures, materials and gun"), *Halden::FRifle::Path(i)); } }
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

void FHaldenCrew::Hide(FLook& L) { if (!L.bOn) return; L.bOn = false; L.Mesh->SetVisibility(false); for (UStaticMeshComponent* G : L.Gun) G->SetVisibility(false); for (UStaticMeshComponent* G : L.Rifle) G->SetVisibility(false); }

void FHaldenCrew::Place(FLook& L, hw::Body& B, bool bGun)
{
	const FVector At = Halden::Spot(B.pos); if (!L.bOn) { L.bOn = true; L.Mesh->SetVisibility(true); } L.Pose.Pose(B.rig, At); if (bMeasure) { FString Where; const double By = L.Pose.Stretch(Where); const int32 k = B.down ? 1 : 0; Seen[k]++; if (By > Worst[k]) { Worst[k] = By; Of[k] = L.Nick + TEXT(" ") + Where; } } if (Light) Light(L.Mesh, At + FVector(0, 0, 100));
	if (!L.Gun.Num()) return; const bool bHeld = bGun && B.armed && B.gunSeen, bShown = bHeld && !B.arm, bLong = bHeld && B.arm; const hw::Pistol& W = B.gun; const hw::V3 Across(0, 0, 1);
	const hw::M4 Bits[5] = { hw::M4::comp(Home[0], hw::Q4()), hw::M4::comp(Home[1] + hw::V3(-W.back(), 0, 0), hw::Q4()), hw::M4::comp(Home[2], hw::Q4::axis(Across, W.hammer())), hw::M4::comp(Home[3], hw::Q4::axis(Across, W.trigger())), hw::M4::comp(Home[4], hw::Q4()) };
	for (int32 i = 0; i < L.Gun.Num(); i++) { const bool bSee = bShown && (i != 4 || W.mag); L.Gun[i]->SetVisibility(bSee); if (bSee) { L.Gun[i]->SetWorldTransform(Halden::Set(B.gunM * Bits[i])); if (Light) Light(L.Gun[i], At + FVector(0, 0, 120)); } }
	if (bLong && !L.Rifle.Num()) for (UStaticMesh* P : LongParts) L.Rifle.Add(Piece(P)); // few ever carry one
	for (int32 i = 0; i < L.Rifle.Num(); i++) { hw::M4 To; const bool bSee = Long->At(i, B.rfl, To) && bLong && i != Halden::FRifle::Light; L.Rifle[i]->SetVisibility(bSee); if (bSee) { L.Rifle[i]->SetWorldTransform(Halden::Set(B.gunM * To)); if (Light) Light(L.Rifle[i], At + FVector(0, 0, 120)); } }
}

void FHaldenCrew::Show(const TArray<FWho>& All, hw::Fallen* Me)
{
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
	for (int32 i = 0; i < All.Num(); i++) if (Has[i]) Place(*Has[i], *All[i].Body, true); for (TUniquePtr<FLook>& L : Looks) if (!L->bUsed) { Hide(*L); L->Who = nullptr; }

	if (!Me) { if (Own) Hide(*Own); if (Shade) Hide(*Shade); return; }
	if (!Own)
	{
		const FString Nick = UTF8_TO_TCHAR(Me->nick.c_str()); Own = Make(Nick, false, Me->rig, false); Shade = Make(Nick, false, Me->rig, true); if (!Own || !Shade) { Own.Reset(); Shade.Reset(); return; }
		Own->Pose.Leave(TEXT("Spine1")); Own->Mesh->SetCastShadow(false); Own->Mesh->bAffectDynamicIndirectLighting = false; // from the chest down, for anyone who looks down; the arms in front of the lens are drawn on their own
	}
	// Up and about, the whole of you is only there as a shadow. On the floor it is a body like any other.
	const bool bUp = Me->visible && Me->veiled, bDown = Me->visible && !Me->veiled; if (bUp) Place(*Own, *Me, false); else Hide(*Own); if (!bUp && !bDown) { Hide(*Shade); return; }
	if (Shade->Mesh->bHiddenInGame != bUp) { Shade->Mesh->SetCastHiddenShadow(bUp); Shade->Mesh->SetHiddenInGame(bUp); for (const auto* Set : { &Shade->Gun, &Shade->Rifle }) for (UStaticMeshComponent* G : *Set) { G->SetCastHiddenShadow(bUp); G->SetHiddenInGame(bUp); } Shade->Mesh->SetAffectDynamicIndirectLighting(!bUp); Shade->Pose.Whole(); if (bUp) { Shade->Pose.Leave(TEXT("L_Clavicle")); Shade->Pose.Leave(TEXT("R_Clavicle")); } } // the arms in front of the lens throw their own shadow; a second pair around them would only darken them
	if (Shade->Who != Me) Start(*Shade, { Me, false }); Place(*Shade, *Me, bDown);
}

void FHaldenCrew::Wound(const hw::Body* Of, int32 Slot, const FVector4& At, const FVector4& Runs)
{
	auto On = [&](FLook* L) { if (!L || L->Who != Of || Slot < 0 || Slot > 5 || (L->At[Slot] == At && L->Runs[Slot] == Runs)) return; L->At[Slot] = At; L->Runs[Slot] = Runs; for (UMaterialInstanceDynamic* S : L->Skins) { S->SetVectorParameterValue(WOUNDS[0][Slot], FLinearColor(At)); S->SetVectorParameterValue(WOUNDS[1][Slot], FLinearColor(Runs)); } };
	for (TUniquePtr<FLook>& L : Looks) On(L.Get()); On(Shade.Get());
}

void FHaldenCrew::Tell() const { for (int32 k = 0; k < 2; k++) UE_LOG(LogHaldenCrew, Display, TEXT("Joints, %s: %lld bodies measured, the furthest out of place by %.2f cm (%s)"), k ? TEXT("down") : TEXT("standing"), Seen[k], Worst[k], *Of[k]); }
