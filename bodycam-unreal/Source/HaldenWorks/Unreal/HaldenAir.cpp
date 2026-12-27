#include "HaldenAir.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "TextureResource.h"

DEFINE_LOG_CATEGORY_STATIC(LogHaldenAir, Log, All);

static const TCHAR* const CARD = TEXT("/Engine/BasicShapes/Plane.Plane"); // a metre wide, facing up; its picture runs along x and y
static constexpr double SunWide = 72.0, SunFar = 60.0; static constexpr int32 SunSize = 1536, MOTES = 2200, FARONES = 620; static const FVector Middle(13.5, -23.0, 3.0); // metres

// ------------------------------------------------------------------ many of one thing
void FHaldenAir::FFlock::Clear() { for (FTransform& T : At) T = FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector); FMemory::Memzero(Data.GetData(), Data.Num() * sizeof(float)); }
void FHaldenAir::FFlock::Put(int32 i, const FVector& X, const FVector& Y, const FVector& Z, const FVector& P) { At[i] = FTransform(FRotationMatrix::MakeFromXZ(X, Z).ToQuat(), P, FVector(X.Size(), Y.Size(), Z.Size())); }
void FHaldenAir::FFlock::Send()
{
	if (!C) return; bool bMoved = false; for (int32 i = 0; i < N && !bMoved; i++) bMoved = !At[i].Equals(Was[i], 0.0); if (bMoved) { C->BatchUpdateInstancesTransforms(0, At, false, false, true); Was = At; }
	if (Wide && FMemory::Memcmp(Data.GetData(), Had.GetData(), Data.Num() * sizeof(float))) { C->SetCustomData(0, N - 1, Data, false); Had = Data; }
}
void FHaldenAir::Flock(FFlock& F, UInstancedStaticMeshComponent* C, int32 N, int32 Wide)
{
	F.C = C; F.N = N; F.Wide = Wide; F.At.SetNum(N); F.Data.SetNumZeroed(N * Wide); F.Clear(); F.Was = F.At; F.Had = F.Data; if (!C) return; C->SetNumCustomDataFloats(Wide); C->RegisterComponent(); C->AddInstances(F.At, false, false, false);
}

UInstancedStaticMeshComponent* FHaldenAir::Make(AActor* Owner, USceneComponent* Under, const TCHAR* Name, const TCHAR* Mesh, const TCHAR* Material, int32 Order)
{
	UStaticMesh* S = LoadObject<UStaticMesh>(nullptr, Mesh); UMaterialInterface* M = Material ? LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Halden/Mat/%s.%s"), Material, Material)) : nullptr;
	if (!S || (Material && !M)) { Missing++; UE_LOG(LogHaldenAir, Error, TEXT("Missing %s: run the setup again, with materials and extras"), S ? Material : Mesh); return nullptr; }
	UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(Owner, Name); C->SetMobility(EComponentMobility::Movable); C->SetupAttachment(Under); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCanEverAffectNavigation(false); C->SetCastShadow(false); C->SetReceivesDecals(false);
	C->bAffectDynamicIndirectLighting = false; C->bAffectDistanceFieldLighting = false; C->bVisibleInRayTracing = false; C->SetTranslucentSortPriority(Order); C->SetStaticMesh(S);
	if (M) { UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, Owner); if (SunSees) D->SetTextureParameterValue(TEXT("Sun"), SunSees); C->SetMaterial(0, D); } Owner->AddInstanceComponent(C); return C;
}

void FHaldenAir::Open(AActor* Owner, USceneComponent* Under, UMaterialParameterCollection* InShared, const FVector& ToSun, TArray<TObjectPtr<UObject>>& Keep)
{
	Of = Owner; Shared = InShared; Sun = ToSun.GetSafeNormal(); Missing = 0; Pictures = 0;
	// The building does not move and neither does the sun, so one picture from up there tells for good where it gets in.
	SunSees = NewObject<UTextureRenderTarget2D>(Owner, TEXT("SunSees")); SunSees->RenderTargetFormat = RTF_R32f; SunSees->ClearColor = FLinearColor(0, 0, 0, 0); SunSees->bAutoGenerateMips = false; SunSees->AddressX = SunSees->AddressY = TA_Clamp; SunSees->InitAutoFormat(SunSize, SunSize); SunSees->UpdateResourceImmediate(true); Keep.Add(SunSees);
	SunEye = NewObject<USceneCaptureComponent2D>(Owner, TEXT("SunEye")); SunEye->SetupAttachment(Under); SunEye->ProjectionType = ECameraProjectionMode::Orthographic; SunEye->OrthoWidth = float(SunWide * 100.0); SunEye->bAutoCalculateOrthoPlanes = false; SunEye->bUpdateOrthoPlanes = false; SunEye->CaptureSource = ESceneCaptureSource::SCS_SceneDepth; SunEye->bCaptureEveryFrame = false; SunEye->bCaptureOnMovement = false; SunEye->TextureTarget = SunSees;
	for (TActorIterator<AActor> It(Owner->GetWorld()); It; ++It) if (It->ActorHasTag(TEXT("sky"))) SunEye->HiddenActors.Add(*It); SunEye->RegisterComponent(); Owner->AddInstanceComponent(SunEye); SunEye->SetWorldLocationAndRotation((Middle + Sun * SunFar) * 100.0, FRotationMatrix::MakeFromX(-Sun).ToQuat());

	Flock(Stains, Make(Owner, Under, TEXT("Blood"), CARD, TEXT("M_Blood"), 0), hw::Air::STAINS, 10); Flock(Holes, Make(Owner, Under, TEXT("Holes"), CARD, TEXT("M_Hole"), 0), hw::Air::HOLES + hw::Air::INDOOR + hw::Air::PEAS, 3);
	Flock(Puffs, Make(Owner, Under, TEXT("Puffs"), CARD, TEXT("M_Puff"), 2), hw::Air::PUFFS + hw::Air::DROPS, 11); Flock(Flash, Make(Owner, Under, TEXT("Flash"), CARD, TEXT("M_Flash"), 3), 9, 3); Flock(Motes, Make(Owner, Under, TEXT("Motes"), CARD, TEXT("M_Mote"), 1), MOTES, 5);
	Flock(Brass, Make(Owner, Under, TEXT("Brass"), TEXT("/Game/Halden/Extras/SM_Case.SM_Case"), nullptr, 0), hw::Air::SHELLS, 0); Flock(Large, Make(Owner, Under, TEXT("LargeBrass"), TEXT("/Game/Halden/Gun/SM_Rifle_Case.SM_Rifle_Case"), nullptr, 0), hw::Air::SHELLS, 0); Flock(Hulls, Make(Owner, Under, TEXT("Hulls"), TEXT("/Game/Halden/Gun/SM_Shotgun_Hull.SM_Shotgun_Hull"), nullptr, 0), hw::Air::SHELLS, 0); Flock(Wads, Make(Owner, Under, TEXT("Wads"), TEXT("/Game/Halden/Gun/SM_Shotgun_Wad.SM_Shotgun_Wad"), nullptr, 0), hw::Air::SHELLS, 0); Flock(Chips, Make(Owner, Under, TEXT("Chips"), TEXT("/Game/Halden/Extras/SM_Chip.SM_Chip"), nullptr, 0), hw::Air::BITS, 0);
	// Every speck of dust is placed by the shader around the lens; here it only gets its numbers. The cards are big so that they always count as in view.
	FRandomStream R(7); for (int32 i = 0; i < MOTES; i++) { Motes.At[i] = FTransform(FQuat::Identity, FVector::ZeroVector, FVector(12.0)); float* D = Motes.Own(i); for (int32 k = 0; k < 4; k++) D[k] = R.FRand(); D[4] = i < FARONES ? 0.f : 1.f; } Motes.Send();

	Lamp = NewObject<UPointLightComponent>(Owner, TEXT("Shot")); Lamp->SetupAttachment(Under); Lamp->SetMobility(EComponentMobility::Movable); Lamp->IntensityUnits = ELightUnits::Candelas; Lamp->Intensity = 0.f; Lamp->AttenuationRadius = 3800.f; Lamp->SourceRadius = 9.f; Lamp->SoftSourceRadius = 12.f; Lamp->LightColor = FColor(0xff, 0xdc, 0xb6); Lamp->IndirectLightingIntensity = 0.f; Lamp->VolumetricScatteringIntensity = 0.f; Lamp->SetVisibility(false); Lamp->RegisterComponent(); Owner->AddInstanceComponent(Lamp); // its light is gone again before anything that gathers light over time could follow
}

/** From a place in metres to the sun's picture: how far across, how far down, how far away. */
void FHaldenAir::SunLooks()
{
	const FTransform T = SunEye->GetComponentTransform(); const FVector At = T.GetLocation() * 0.01, F = T.GetUnitAxis(EAxis::X), R = T.GetUnitAxis(EAxis::Y), U = T.GetUnitAxis(EAxis::Z);
	if (UMaterialParameterCollectionInstance* P = Of->GetWorld()->GetParameterCollectionInstance(Shared)) { P->SetVectorParameterValue(TEXT("SunX"), FVector4(R / SunWide, 0.5 - (At | R) / SunWide)); P->SetVectorParameterValue(TEXT("SunY"), FVector4(-U / SunWide, 0.5 + (At | U) / SunWide)); P->SetVectorParameterValue(TEXT("SunZ"), FVector4(F, -(At | F))); }
	SunEye->CaptureScene();
}

void FHaldenAir::Check(AActor* Owner)
{
	if (!SunSees) return; TArray<FLinearColor> Px; FTextureRenderTargetResource* Res = SunSees->GameThread_GetRenderTargetResource(); FReadSurfaceDataFlags Flags(RCM_MinMax); if (!Res || !Res->ReadLinearColorPixels(Px, Flags) || Px.Num() < SunSize * SunSize) { UE_LOG(LogHaldenAir, Error, TEXT("Cannot read what the sun sees")); return; }
	const FTransform T = SunEye->GetComponentTransform(); FRandomStream R(3); int32 Same = 0, All = 0; double Off = 0;
	for (int32 i = 0; i < 400; i++) { const double X = R.FRandRange(0.2f, 0.8f), Y = R.FRandRange(0.2f, 0.8f); const FVector A = T.GetLocation() + T.GetUnitAxis(EAxis::Y) * (X - 0.5) * SunWide * 100.0 - T.GetUnitAxis(EAxis::Z) * (Y - 0.5) * SunWide * 100.0; FHitResult H; if (!Owner->GetWorld()->LineTraceSingleByChannel(H, A, A - Sun * 14000.0, ECC_Visibility, FCollisionQueryParams(SCENE_QUERY_STAT(HaldenSun), true))) continue; const double D = Px[int32(Y * SunSize) * SunSize + int32(X * SunSize)].R - H.Distance; All++; if (FMath::Abs(D) < 25.0) { Same++; Off += D; } }
	UE_LOG(LogHaldenAir, Display, TEXT("The sun's picture agrees with %d of %d rays, on average %.1f cm further"), Same, All, Same ? Off / Same : 0.0);
}

void FHaldenAir::Show(const hw::Air& A, const hw::Doors* Doors, const hw::Cam& Cam, const hw::Player& Me)
{
	if (!Of) return; if (++Pictures == 40 && SunEye) SunLooks(); const hw::V3 Eye = Cam.p; const FQuat See = Halden::View(Cam.q); const FVector Ahead = See.GetAxisX(), Right = See.GetAxisY(), Up = See.GetAxisZ();
	if (UMaterialParameterCollectionInstance* P = Of->GetWorld()->GetParameterCollectionInstance(Shared))
	{
		auto Set = [&](const TCHAR* Name, const FVector& V, double W) { P->SetVectorParameterValue(Name, FVector4(V, W)); }; P->SetScalarParameterValue(TEXT("Now"), float(A.now)); Set(TEXT("Eye"), Halden::Way(Eye), 0); Set(TEXT("Look"), Ahead, 0); Set(TEXT("Torch"), Halden::Way(Me.torch.pos), Me.torch.on ? 1 : 0); Set(TEXT("Way"), Halden::Way(Me.torch.dir), 1); Set(TEXT("Burst"), Halden::Way(A.burst), A.burstK);
		static const TCHAR* const BLAST[4] = { TEXT("Blast0"), TEXT("Blast1"), TEXT("Blast2"), TEXT("Blast3") }; static const TCHAR* const JET[4] = { TEXT("Jet0"), TEXT("Jet1"), TEXT("Jet2"), TEXT("Jet3") }; for (int32 i = 0; i < 4; i++) { Set(BLAST[i], Halden::Way(A.shoves[i].p), A.shoves[i].t); Set(JET[i], Halden::Way(A.shoves[i].d), A.shoves[i].k); }
		static const TCHAR* const RING[8] = { TEXT("Ring0"), TEXT("Ring1"), TEXT("Ring2"), TEXT("Ring3"), TEXT("Ring4"), TEXT("Ring5"), TEXT("Ring6"), TEXT("Ring7") }; for (int32 i = 0; i < 8; i++) { const hw::Air::Ring& R = A.rings[i]; Set(RING[i], FVector(R.x, R.north, R.t), R.t >= 0 ? R.k : 0); }
	}
	Lamp->SetVisibility(A.lampK > 0); if (A.lampK > 0) { Lamp->SetWorldLocation(Halden::Spot(A.lamp)); Lamp->SetIntensity(float(A.lampK)); }

	// Cards that turn to the lens. What flies fast is drawn out along its way, as far as it gets while the shutter is open.
	Puffs.Clear(); const double Open = 0.009;
	auto Streak = [&](int32 i, const hw::V3& At, const hw::V3& Going, double Thick, double Least) { const FVector P = Halden::Spot(At), V = Halden::Way(Going) * Open, To = (Halden::Spot(Eye) - P).GetSafeNormal(); FVector X = V - To * (V | To); const double L = X.Size(); X = L > 1e-4 ? X / L : Right; Puffs.Put(i, X * (L + Thick), FVector::CrossProduct(To, X) * FMath::Max(Thick, Least), To, P); return Thick / (L + Thick); };
	for (int32 i = 0; i < hw::Air::PUFFS; i++)
	{
		const hw::Puff& O = A.puffs[i]; if (O.life <= 0) continue; const double K = FMath::Min(1.0, 1.0 - O.life / O.max), S = O.size + O.grow * (1.0 - FMath::Cube(1.0 - K)), Thick = O.a * FMath::Pow(1.0 - K, 1.6) * FMath::Min(1.0, K * 14.0); if (Thick < 0.002) continue; const bool bLine = O.hot || O.grow <= 0; double Share = 1.0; const double Least = (Halden::Way(O.p - Eye) | Ahead) * 0.0012;
		if (bLine) Share = Streak(i, O.p, O.v, S, Least); else { const double C = FMath::Cos(O.rot), N = FMath::Sin(O.rot); Puffs.Put(i, (Right * C + Up * N) * S, (Up * C - Right * N) * S, -Ahead, Halden::Spot(O.p)); }
		float* D = Puffs.Own(i); const hw::V3 Made = O.hot ? hw::V3() : O.tint; D[0] = Made.x; D[1] = Made.y; D[2] = Made.z; D[3] = float(bLine ? Thick * FMath::Pow(Share, 0.35) : Thick * 0.55); D[4] = O.c.x; D[5] = O.c.y; D[6] = O.c.z; D[7] = float(O.seed * 0.99); D[8] = float(K); D[9] = float(S); D[10] = bLine ? 1.f : 0.f;
	}
	for (int32 k = 0; k < hw::Air::DROPS; k++)
	{
		const hw::Air::Drop& O = A.drops[k]; if (O.t <= 0) continue; const int32 i = hw::Air::PUFFS + k; const double Share = Streak(i, O.p, O.v, O.r, FMath::Max(0.0, (Halden::Way(O.p - Eye) | Ahead) * 0.0016)); float* D = Puffs.Own(i); D[0] = 0.19f; D[1] = 0.011f; D[2] = 0.009f; D[3] = float(FMath::Pow(Share, 0.45)); D[4] = O.c.x; D[5] = O.c.y; D[6] = O.c.z; D[9] = float(O.r); D[10] = 2.f;
	}
	Puffs.Send();

	Flash.Clear();
	for (int32 i = 0; i < 3; i++) for (int32 k = 0; k < 3; k++)
	{
		const hw::Air::Flash& F = A.flashes[i]; const hw::Air::Flash::Part& O = F.m[k]; if (!O.on || F.t <= 0) continue; const FVector P = Halden::Spot(O.p), W = Halden::Way(O.d), To = (Halden::Spot(Eye) - P).GetSafeNormal(); const int32 j = i * 3 + k;
		if (k == 0) { const FVector S = FVector::CrossProduct(W, To).GetSafeNormal(UE_SMALL_NUMBER, Up); Flash.Put(j, W * O.sx, S * O.sy, FVector::CrossProduct(W, S), P + W * O.sx * 42.0); } else Flash.Put(j, Right * O.sy, Up * O.sy, -Ahead, P + W * O.sx * 30.0);
		float* D = Flash.Own(j); D[0] = k == 0 ? 1.f : 0.f; D[1] = float(O.seed); D[2] = float(O.heat);
	}
	Flash.Send();

	Holes.Clear(); auto Hole = [&](int32 i, const hw::Air::Hole& H, const hw::V3& P, const hw::Q4& Q) {
		hw::V3 N = Q * hw::V3(0, 0, 1), U = Q * hw::V3(0, 1, 0), R = Q * hw::V3(1, 0, 0); if (H.in == 2 && std::abs(N.y) < 0.7) { U = hw::normV(hw::V3(0, 1, 0) - N * N.y); R = U.cross(N); } // wood splits along its grain
		Holes.Put(i, Halden::Way(R) * H.s, Halden::Way(U * -1.0) * H.s, Halden::Way(N), Halden::Spot(P)); float* D = Holes.Own(i); D[0] = float(i % 4); D[1] = float(H.in); D[2] = float(H.s); };
	for (int32 i = 0; i < hw::Air::HOLES; i++) if (A.holes[i].on) Hole(i, A.holes[i], A.holes[i].p, A.holes[i].q);
	auto InDoor = [&](int32 i, const hw::Air::Hole& H) { if (!Doors || !H.on || H.door < 0 || H.door >= int32(Doors->all.size())) return; const hw::Leaf& L = *Doors->all[size_t(H.door)]; const hw::Q4 Q = hw::Q4::axis(hw::V3(0, 1, 0), L.angle()); Hole(i, H, hw::V3(L.x, 0, -L.y) + Q * hw::V3(H.p.x, H.p.y, -(L.vc + H.p.z * (hw::Doors::T + 0.0012))), Q * H.q); };
	for (int32 i = 0; i < hw::Air::INDOOR; i++) InDoor(hw::Air::HOLES + i, A.indoor[i]);
	for (int32 i = 0; i < hw::Air::PEAS; i++) { const hw::Air::Hole& H = A.peas[i]; const int32 j = hw::Air::HOLES + hw::Air::INDOOR + i; if (H.on && H.door < 0) Hole(j, H, H.p, H.q); else InDoor(j, H); } // what a load of buckshot leaves
	Holes.Send();

	Stains.Clear();
	for (int32 i = 0; i < hw::Air::STAINS; i++) { const hw::Air::Stain& S = A.stains[i]; if (!S.on) continue; Stains.Put(i, Halden::Way(S.x) * S.w, Halden::Way(S.y) * -S.h, Halden::Way(S.z), Halden::Spot(S.p)); float* D = Stains.Own(i); const double V[10] = { double(S.kind), S.cx, S.cy, S.cs, S.seed, S.birth, S.rate, S.amount, S.w, S.h }; for (int32 k = 0; k < 10; k++) D[k] = float(V[k]); }
	Stains.Send();

	auto Solid = [&](FFlock& F, const hw::Air::Bit* L, int32 Kind, double Shift) { F.Clear(); for (int32 i = 0; i < F.N; i++) if (L[i].used && L[i].big == Kind) F.At[i] = FTransform(Halden::Turn(L[i].q), Halden::Spot(L[i].p + L[i].q * hw::V3(Shift, 0, 0)), FVector(L[i].s)); F.Send(); }; Solid(Brass, A.shells, hw::Air::BRASS, 0.0); Solid(Large, A.shells, hw::Air::LARGE, 0.0116); Solid(Hulls, A.shells, hw::Air::HULL, -0.0348); Solid(Wads, A.shells, hw::Air::WAD, -0.0158); Solid(Chips, A.bits, hw::Air::BRASS, 0.0); // a rifle case has its zero where the whole round has it, a good centimetre in front of its own middle; a hull and a wad have it at their back end
	if (Light) for (const FFlock* F : { &Brass, &Large, &Hulls, &Wads, &Chips }) if (F->C) Light(F->C, Halden::Spot(Eye));
	if (Motes.C) Motes.C->SetWorldLocation(Halden::Spot(Eye));
}
