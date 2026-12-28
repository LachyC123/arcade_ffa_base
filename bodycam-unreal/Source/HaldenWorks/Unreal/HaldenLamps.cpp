#include "HaldenLamps.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/RectLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

DEFINE_LOG_CATEGORY_STATIC(LogHaldenLamps, Log, All);
static TAutoConsoleVariable<float> TubeLight(TEXT("Halden.Tubes"), 2.6f, TEXT("How much light the tubes in the corridor and the washroom give; 1 is what the web game was baked with")), BulbLight(TEXT("Halden.Bulb"), 16.f, TEXT("Candelas of the one lamp in the hall that still burns, 0 for none")), CagedLight(TEXT("Halden.Caged"), 1.9f, TEXT("Candelas of the two lamps on the wall that still have a bulb, 0 for none"));

void FHaldenLamps::Open(AActor* Owner, USceneComponent* Under, TArray<TObjectPtr<UObject>>& Keep)
{
	UWorld* World = Owner->GetWorld(); int32 Fixed = 0; double Best = 1e9;
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		UStaticMeshComponent* C = It->GetStaticMeshComponent(); if (!C || C->ComponentTags.Num() < 2 || C->ComponentTags[1] != TEXT("hanging_industrial_lamp")) continue; if (C->Mobility != EComponentMobility::Movable) { Fixed++; continue; }
		const FBox B = C->Bounds.GetBox(); const FVector Top(C->GetComponentLocation().X, C->GetComponentLocation().Y, B.Max.Z); FOne O; O.C = C; O.Away = C->GetComponentLocation() - Top; O.Turn = C->GetComponentQuat(); O.Scale = C->GetComponentScale(); Ones.Add(O); Hung.add(Halden::Spot(Top), (B.Max.Z - B.Min.Z) * 0.01 * 0.84, B.GetExtent().X * 0.01);
		if (const double D = FVector::Dist2D(Top, FVector(1300, -2750, 0)); D < Best) { Best = D; Lit = Ones.Num() - 1; } // the one at the dark end
	}
	if (Fixed || !Ones.Num()) UE_LOG(LogHaldenLamps, Error, TEXT("%d lamps cannot swing: run the setup again, with map"), Fixed);
	for (TActorIterator<ARectLight> It(World); It; ++It) if (It->ActorHasTag(TEXT("LampLight"))) if (URectLightComponent* C = Cast<URectLightComponent>(It->GetLightComponent())) { FTube T; T.C = C; T.Own = C->Intensity; T.bSick = C->Intensity < 15.f; T.Phase = float(Tubes.Num()) * 17.3f; Tubes.Add(T); }
	if (Lit >= 0)
	{
		Burning = NewObject<USpotLightComponent>(Owner, TEXT("HungLight")); Burning->SetMobility(EComponentMobility::Movable); Burning->SetupAttachment(Under); Burning->IntensityUnits = ELightUnits::Candelas; Burning->Intensity = 0.f; Burning->AttenuationRadius = 1500.f; Burning->OuterConeAngle = 66.f; Burning->InnerConeAngle = 38.f; Burning->SourceRadius = 3.5f; Burning->bUseTemperature = true; Burning->Temperature = 2750.f; Burning->VolumetricScatteringIntensity = 1.6f; Burning->SetCastShadows(true); Burning->RegisterComponent(); Owner->AddInstanceComponent(Burning);
		UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")); UMaterialInterface* Hot = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Halden/Mat/MI_X_bulb.MI_X_bulb"));
		if (M && Hot) { Bulb = NewObject<UStaticMeshComponent>(Owner, TEXT("HungBulb")); Bulb->SetMobility(EComponentMobility::Movable); Bulb->SetupAttachment(Under); Bulb->SetCollisionEnabled(ECollisionEnabled::NoCollision); Bulb->SetCastShadow(false); Bulb->bAffectDynamicIndirectLighting = false; Bulb->bAffectDistanceFieldLighting = false; Bulb->SetStaticMesh(M); Bulb->SetMaterial(0, Hot); Bulb->RegisterComponent(); Owner->AddInstanceComponent(Bulb); Keep.Add(Hot); }
		else UE_LOG(LogHaldenLamps, Error, TEXT("Missing MI_X_bulb: run the setup again, with materials"));
	}
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		UStaticMeshComponent* C = It->GetStaticMeshComponent(); if (!C || C->ComponentTags.Num() < 2 || C->ComponentTags[1] != TEXT("industrial_wall_lamp")) continue;
		FCaged K; K.C = C; const FVector Out = FVector(C->Bounds.Origin.X < 1300.0 ? 1 : -1, 0, 0); K.Wire = C->Bounds.Origin + Out * 1.5; Caged.Add(K); // they hang on the long walls and look into the hall
	}
	Caged.Sort([](const FCaged& A, const FCaged& B) { return A.Wire.Y < B.Wire.Y; });
	for (int32 i = 0; i < Caged.Num(); i++)
	{
		FCaged& K = Caged[i]; const int32 Named = K.C->GetMaterialIndex(TEXT("M_industrial_wall_lamp_glass")), Slot = Named >= 0 ? Named : K.C->GetNumMaterials() - 1; K.Glass = K.C->CreateDynamicMaterialInstance(Slot); if (K.Glass) { Keep.Add(K.Glass); K.Glass->SetVectorParameterValue(TEXT("Bulb"), FLinearColor(float(K.Wire.X) * 0.01f, float(K.Wire.Y) * 0.01f, float(K.Wire.Z) * 0.01f, 0.f)); }
		if (i % 3 != 1) continue; K.bLoose = i > 2;
		K.Glow = NewObject<UPointLightComponent>(Owner, *FString::Printf(TEXT("CagedLight%d"), i)); K.Glow->SetMobility(EComponentMobility::Movable); K.Glow->SetupAttachment(Under); K.Glow->IntensityUnits = ELightUnits::Candelas; K.Glow->Intensity = 0.f; K.Glow->AttenuationRadius = 520.f; K.Glow->SourceRadius = 7.f; K.Glow->bUseTemperature = true; K.Glow->Temperature = 2850.f; K.Glow->SetCastShadows(false); K.Glow->RegisterComponent(); Owner->AddInstanceComponent(K.Glow); K.Glow->SetWorldLocation(K.Wire + (K.Wire - K.C->GetComponentLocation()).GetSafeNormal2D() * 14.0);
	}
	UE_LOG(LogHaldenLamps, Display, TEXT("Lamps: %d hang on chains, %d tubes, %d in cages"), Ones.Num(), Tubes.Num(), Caged.Num());
}

void FHaldenLamps::Struck(const hw::Hit& H, const hw::V3& D, hw::Game& G)
{
	for (FCaged& K : Caged) if (!K.bBroken && FVector::DistSquared(Halden::Spot(H.p), K.Wire) < 26.0 * 26.0)
	{
		K.bBroken = true; hw::Snd N; N.gain = 0.8; N.pos = H.p; N.wet = 0.6; N.rate = hw::rand(1.05, 1.25); N.delay = 0; G.audio.play("glass", N); // the bulb goes out, the cage keeps most of the glass
		for (int32 k = 0; k < 5; k++) { const hw::V3 V(hw::rand(-1.2, 1.2), hw::rand(-1.4, 0.6), hw::rand(-1.2, 1.2)); G.fx.bit(H.p, V, 20, hw::rand(0.3, 0.8)); } return;
	}
	const int32 i = Hung.hit(H.p, D); if (i < 0) return; hw::Hanging::Lamp& L = Hung.all[size_t(i)]; hw::Snd S; S.gain = 0.5; S.pos = L.middle(); S.wet = 0.7; S.rate = hw::rand(0.5, 0.62); S.delay = 0.05; G.audio.play("metal", S); // a big empty shade rings
	if (i != Lit || L.broken || H.p.y > L.top.y - L.len * 0.86) return; L.broken = true; S.gain = 1.1; S.rate = hw::rand(1.0, 1.2); S.delay = 0; G.audio.play("glass", S);
	const hw::V3 At = L.top + L.q() * hw::V3(0, -L.len * 1.1, 0); for (int32 k = 0; k < 7; k++) { const hw::V3 V(hw::rand(-1.6, 1.6), hw::rand(-2.4, 0.2), hw::rand(-1.6, 1.6)); G.fx.bit(At, V, 20, hw::rand(0.4, 1.0)); } for (int32 k = 0; k < 3; k++) { const hw::V3 V(hw::rand(-0.4, 0.4), hw::rand(-0.5, 0.1), hw::rand(-0.4, 0.4)); hw::PuffO O; O.size = 0.05; O.grow = hw::rand(0.3, 0.5); O.life = hw::rand(0.5, 1.1); O.a = 0.2; O.c = { 0.7, 0.69, 0.66 }; O.drag = 4; G.fx.puff(At, V, O); }
}

void FHaldenLamps::Show(float Dt, const hw::Air& Fx, bool bBaked)
{
	for (const hw::Air::Shove& S : Fx.shoves) if (S.t < Dt * 0.99) Hung.push(S.p, 9, 0.22 * S.k); // the gas of a shot
	Clock += Dt; Hung.update(Dt);
	for (int32 i = 0; i < Ones.Num(); i++) { const hw::Hanging::Lamp& L = Hung.all[size_t(i)]; const FOne& O = Ones[i]; const FQuat Q = Halden::Turn(L.q()); O.C->SetWorldTransform(FTransform(Q * O.Turn, Halden::Spot(L.top) + Q.RotateVector(O.Away), O.Scale)); if (Light) Light(O.C, Halden::Spot(L.middle())); }
	if (Burning)
	{
		const hw::Hanging::Lamp& L = Hung.all[size_t(Lit)]; const FQuat Q = Halden::Turn(L.q()); const FVector Down = Q.RotateVector(FVector(0, 0, -1)), At = Halden::Spot(L.top) + Down * (L.len * 100.0 * 1.10); const float Now = bBaked || L.broken ? 0.f : BulbLight.GetValueOnGameThread() * (1.f + 0.03f * float(hw::noise1(Clock * 7.0, 3)));
		Burning->SetVisibility(Now > 0.f); if (Now > 0.f) { Burning->SetWorldLocationAndRotation(At, FRotationMatrix::MakeFromX(Down).ToQuat()); Burning->SetIntensity(Now); } if (Bulb) { Bulb->SetVisibility(Now > 0.f); Bulb->SetWorldLocationAndRotation(At - Down * 5.0, Q); Bulb->SetWorldScale3D(FVector(0.075, 0.075, 0.10)); }
	}
	for (int32 i = 0; i < Caged.Num(); i++)
	{
		FCaged& K = Caged[i]; if (!K.Glow) continue; double B = 0.93 + 0.07 * hw::noise1(Clock * 9.0, i * 7.0); if (K.bLoose) { const double A = hw::noise1(Clock * 0.7, 41.0), F = hw::noise1(Clock * 31.0, 42.0); if (A > 0.42) B *= F > -0.1 ? 0.85 : 0.06; else if (A < -0.75) B *= 0.02; } // it lights when the wire happens to touch
		const float Now = bBaked || K.bBroken ? 0.f : float(CagedLight.GetValueOnGameThread() * B); if (FMath::IsNearlyEqual(Now, K.Was, 0.01f)) continue; K.Was = Now; K.Glow->SetVisibility(Now > 0.f); K.Glow->SetIntensity(Now); if (K.Glass) K.Glass->SetVectorParameterValue(TEXT("Bulb"), FLinearColor(float(K.Wire.X) * 0.01f, float(K.Wire.Y) * 0.01f, float(K.Wire.Z) * 0.01f, Now * 2.3f));
	}
	for (const FTube& T : Tubes) { double K = TubeLight.GetValueOnGameThread(); if (T.bSick) { const double A = hw::noise1(Clock * 1.3, T.Phase), B = hw::noise1(Clock * 23.0, T.Phase + 1); K *= 1.0 + 0.25 * A - (A > 0.55 && B > 0 ? 0.75 : 0.0); } T.C->SetIntensity(float(T.Own * K)); } // a tube near its end stutters now and then
}
