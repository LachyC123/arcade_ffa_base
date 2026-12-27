#include "HaldenLoose.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"

DEFINE_LOG_CATEGORY_STATIC(LogHaldenLoose, Log, All);
using UE::Geometry::FDynamicMesh3; using UE::Geometry::FIndex3i;

static const TCHAR* const PARTS[6] = { TEXT("Pistol_Body"), TEXT("Pistol_Slide"), TEXT("Pistol_Hammer"), TEXT("Pistol_Trigger"), TEXT("Pistol_Mag"), TEXT("WeaponLight") };
static constexpr double THICK = 0.3; // window glass, centimetres
static constexpr int32 FACES = 8;    // of one splinter: front, back, and two for each side

// ------------------------------------------------------------------ meshes that change
static FDynamicMesh3 Fresh() { FDynamicMesh3 M; M.EnableAttributes(); return M; }
/** One triangle, facing N, with its own corners. */
static void Add(FDynamicMesh3& M, FVector A, FVector B, FVector C, const FVector& N, FVector2f Ua, FVector2f Ub, FVector2f Uc)
{
	if (((C - A).Cross(B - A) | N) < 0) { Swap(B, C); Swap(Ub, Uc); } auto* Normals = M.Attributes()->PrimaryNormals(); auto* UVs = M.Attributes()->PrimaryUV(); const FVector3f F(N);
	const FIndex3i V(M.AppendVertex(A), M.AppendVertex(B), M.AppendVertex(C)); const int32 T = M.AppendTriangle(V); if (T < 0) return; Normals->SetTriangle(T, FIndex3i(Normals->AppendElement(F), Normals->AppendElement(F), Normals->AppendElement(F))); UVs->SetTriangle(T, FIndex3i(UVs->AppendElement(Ua), UVs->AppendElement(Ub), UVs->AppendElement(Uc)));
}
/** The eight triangles of a splinter with thickness, always in the same order. u in the picture: 1 on the broken edge. */
template <class F> static void Splinter(const FVector (&P)[3], F&& Out)
{
	const FVector N = (P[1] - P[0]).Cross(P[2] - P[0]).GetSafeNormal(UE_DOUBLE_SMALL_NUMBER, FVector::UpVector), H = N * THICK * 0.5, Mid = (P[0] + P[1] + P[2]) / 3.0; Out(P[0] + H, P[1] + H, P[2] + H, N, 0.f); Out(P[0] - H, P[1] - H, P[2] - H, -N, 0.f);
	for (int32 i = 0; i < 3; i++) { const FVector A = P[i], B = P[(i + 1) % 3]; FVector S = (B - A).Cross(N).GetSafeNormal(); if (((A - Mid) | S) < 0) S = -S; Out(A + H, B + H, B - H, S, 1.f); Out(A + H, B - H, A - H, S, 1.f); }
}

UDynamicMeshComponent* FHaldenLoose::Mesh(const TCHAR* Name, const TCHAR* Material, int32 Order)
{
	UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Halden/Mat/%s.%s"), Material, Material)); if (!M) UE_LOG(LogHaldenLoose, Error, TEXT("Missing %s: run the setup again, with pictures and materials"), Material);
	UDynamicMeshComponent* C = NewObject<UDynamicMeshComponent>(Owner, Name); C->SetMobility(EComponentMobility::Movable); C->SetupAttachment(Under); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCanEverAffectNavigation(false); C->SetCastShadow(false); C->SetReceivesDecals(false); C->bAffectDynamicIndirectLighting = false; C->bAffectDistanceFieldLighting = false; C->SetEnableRaytracing(false); C->SetTranslucentSortPriority(Order); C->SetTangentsType(EDynamicMeshComponentTangentsMode::NoTangents);
	if (M) C->SetMaterial(0, M); C->RegisterComponent(); Owner->AddInstanceComponent(C); return C;
}

// ------------------------------------------------------------------ opening
void FHaldenLoose::Open(AActor* InOwner, USceneComponent* InUnder, hw::Game& Game, const hw::Json& Shapes, const hw::V3* InHome, const Halden::FRifle* InLong, const Halden::FShotgun* InPump, TArray<TObjectPtr<UObject>>& Keep)
{
	Owner = InOwner; Under = InUnder; Home = InHome; Long = InLong; Pump = InPump; Things = std::make_unique<hw::Loose>(Game, Shapes); Papers = std::make_unique<hw::Papers>(Game, 8); UWorld* World = Owner->GetWorld();
	// Every loose thing the setup has placed, found by name and place. From here on the core looks after it, so rays against the building go through it.
	TMap<FString, TArray<UStaticMeshComponent*>> Here; for (TActorIterator<AStaticMeshActor> It(World); It; ++It) { UStaticMeshComponent* C = It->GetStaticMeshComponent(); if (!C || !C->ComponentTags.Num()) continue; if (C->ComponentTags.Num() > 1 && C->ComponentTags.Contains(FName(TEXT("loose")))) Here.FindOrAdd(C->ComponentTags[1].ToString()).Add(C); else if (C->ComponentTags[0] == TEXT("glass")) C->SetVisibility(false); } // the windows are drawn here instead, pane by pane
	double Off = 0; int32 Lost = 0; for (auto& X : Things->all)
	{
		UStaticMeshComponent* Best = nullptr; const FVector At = Halden::Spot(X->p - X->q * X->mid); double Far = 400.0; if (TArray<UStaticMeshComponent*>* L = Here.Find(UTF8_TO_TCHAR(X->name.c_str()))) for (UStaticMeshComponent* C : *L) if (const double D = FVector::Dist(C->GetComponentLocation(), At); D < Far) { Far = D; Best = C; } if (!Best || Far > 5.0) { Lost++; continue; }
		Off = FMath::Max(Off, Far + FMath::RadiansToDegrees(Best->GetComponentQuat().AngularDistance(Halden::Turn(X->q)))); Best->SetCollisionEnabled(ECollisionEnabled::QueryOnly); Best->SetCollisionResponseToAllChannels(ECR_Ignore); FProp P; P.Of = X.get(); P.C = Best; P.P = X->p; P.Q = X->q; P.Scale = Best->GetComponentScale(); Props.Add(P);
	}
	if (Lost) UE_LOG(LogHaldenLoose, Error, TEXT("%d loose things are not in the map"), Lost);
	Things->exact = [this](const hw::Thing& X, const hw::V3& O, const hw::V3& D, double Reach, double& T, hw::V3& N) { for (const FProp& P : Props) if (P.Of == &X) { FHitResult H; const FVector A = Halden::Spot(O); if (!P.C->LineTraceComponent(H, A, A + Halden::Way(D) * Reach * 100.0, FCollisionQueryParams(SCENE_QUERY_STAT(HaldenThing), true))) return false; T = H.Distance * 0.01; N = Halden::Way(FVector(H.ImpactNormal)); return true; } return false; };
	for (int32 i = 0; i < 6; i++) { Parts[i] = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Halden/Gun/SM_%s.SM_%s"), PARTS[i], PARTS[i])); if (Parts[i]) Keep.Add(Parts[i]); } for (int32 i = 0; i < Halden::FRifle::LYING; i++) { Bits[i] = LoadObject<UStaticMesh>(nullptr, *Halden::FRifle::Path(i)); if (Bits[i]) Keep.Add(Bits[i]); } Taped = LoadObject<UStaticMesh>(nullptr, *Halden::FRifle::Path(Halden::FRifle::Light)); if (Taped) Keep.Add(Taped); for (int32 i = 0; i < Halden::FShotgun::PARTS; i++) { Pumped[i] = LoadObject<UStaticMesh>(nullptr, *Halden::FShotgun::Path(i)); if (Pumped[i]) Keep.AddUnique(Pumped[i]); }

	Panes = Mesh(TEXT("Panes"), TEXT("M_Glass"), -2); Rims = Mesh(TEXT("Rims"), TEXT("M_Shard"), -1); Flying = Mesh(TEXT("Shards"), TEXT("M_Shard"), 0);
	{ FDynamicMesh3 M = Fresh(); const FVector P[3] = {}; for (int32 i = 0; i < hw::Panes::FLY; i++) Splinter(P, [&](const FVector& A, const FVector& B, const FVector& C, const FVector& N, float Edge) { const float Own = float(i % 17) / 17.f; Add(M, A, B, C, N, { Edge, Own }, { Edge, Own }, { Edge, Own }); }); Flying->SetMesh(MoveTemp(M)); Flying->SetVisibility(false); }
	if (UStaticMesh* Card = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"))) if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Halden/Mat/M_Cracks.M_Cracks")))
	{
		Webs = NewObject<UInstancedStaticMeshComponent>(Owner, TEXT("Cracks")); Webs->SetMobility(EComponentMobility::Movable); Webs->SetupAttachment(Under); Webs->SetCollisionEnabled(ECollisionEnabled::NoCollision); Webs->SetCastShadow(false); Webs->SetReceivesDecals(false); Webs->bAffectDynamicIndirectLighting = false; Webs->bAffectDistanceFieldLighting = false; Webs->bVisibleInRayTracing = false; Webs->SetTranslucentSortPriority(-1);
		Webs->SetStaticMesh(Card); Webs->SetMaterial(0, M); Webs->RegisterComponent(); Owner->AddInstanceComponent(Webs); TArray<FTransform> None; None.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), hw::Panes::MARKS); Webs->AddInstances(None, false, false, false);
	}

	// Paper has two sides: the printed one and, a hair below it, the blank one.
	for (size_t s = 0; s < Papers->list.size(); s++)
	{
		const hw::Papers::Sheet& S = Papers->list[s]; constexpr int32 NX = hw::Papers::NX, NZ = hw::Papers::NZ; FVector P[NX * NZ], N[NX * NZ]; for (int32 i = 0; i < NX * NZ; i++) { P[i] = Halden::Spot(S.pt[i]); N[i] = FVector::ZeroVector; }
		for (int32 z = 0; z < NZ; z++) for (int32 x = 0; x < NX; x++) { const FVector X = P[z * NX + FMath::Min(x + 1, NX - 1)] - P[z * NX + FMath::Max(x - 1, 0)], Y = P[FMath::Min(z + 1, NZ - 1) * NX + x] - P[FMath::Max(z - 1, 0) * NX + x]; FVector U = X.Cross(Y).GetSafeNormal(); N[z * NX + x] = U.Z < 0 ? -U : U; }
		FDynamicMesh3 M = Fresh(); auto* Normals = M.Attributes()->PrimaryNormals(); auto* UVs = M.Attributes()->PrimaryUV();
		for (int32 Side = 0; Side < 2; Side++)
		{
			const double Way = Side ? -1.0 : 1.0; int32 V[NX * NZ]; for (int32 i = 0; i < NX * NZ; i++) { V[i] = M.AppendVertex(P[i] - (Side ? N[i] * 0.03 : FVector::ZeroVector)); Normals->AppendElement(FVector3f(N[i] * Way)); const float U = float(i % NX) / (NX - 1), W = float(i / NX) / (NZ - 1); UVs->AppendElement(Side ? FVector2f(0.04f + U * 0.05f, 1.f - (0.955f + W * 0.03f)) : FVector2f(U, 1.f - W)); }
			for (int32 z = 0; z + 1 < NZ; z++) for (int32 x = 0; x + 1 < NX; x++) { const int32 a = z * NX + x, b = a + 1, c = a + NX, d = c + 1; for (FIndex3i T : { FIndex3i(a, b, d), FIndex3i(a, d, c) }) { if (((P[T.C] - P[T.A]).Cross(P[T.B] - P[T.A]).Z * Way) < 0) Swap(T.B, T.C); const int32 First = Side * NX * NZ, Id = M.AppendTriangle(FIndex3i(V[T.A], V[T.B], V[T.C])); const FIndex3i E(First + T.A, First + T.B, First + T.C); if (Id >= 0) { Normals->SetTriangle(Id, E); UVs->SetTriangle(Id, E); } } }
		}
		UDynamicMeshComponent* C = Mesh(*FString::Printf(TEXT("JobCard%d"), int32(s)), TEXT("MI_JobCard"), 0); C->SetCastShadow(true); C->SetMesh(MoveTemp(M)); Cards.Add(C); Was.Add(FVector(1e9));
	}
	UE_LOG(LogHaldenLoose, Display, TEXT("Loose: %d things, %d panes, %d job cards; the furthest thing is %.2f out of place"), Props.Num(), int32(Things->panes.list.size()), Cards.Num(), Off);
}

// ------------------------------------------------------------------ glass
/** What still hangs in the frames. */
void FHaldenLoose::Windows()
{
	const hw::Panes& G = Things->panes; if (G.changed == Changed && int32(G.stay.size()) == Stay) return; Changed = G.changed; Stay = int32(G.stay.size()); FDynamicMesh3 M = Fresh(), R = Fresh(); const FVector2f Z(0.f, 0.f);
	for (const hw::Panes::Pane& P : G.list) if (!P.gone) for (const hw::Panes::Tri& T : P.t) Add(M, Halden::Spot(T[0]), Halden::Spot(T[1]), Halden::Spot(T[2]), P.alongX ? FVector(1, 0, 0) : FVector(0, 1, 0), Z, Z, Z);
	int32 i = 0; for (const hw::Panes::Tri& T : G.stay) { const FVector P[3] = { Halden::Spot(T[0]), Halden::Spot(T[1]), Halden::Spot(T[2]) }; const float Own = float(i++ % 17) / 17.f; int32 k = 0; Splinter(P, [&](const FVector& A, const FVector& B, const FVector& C, const FVector& N, float Edge) { if (k++ == 0) Add(M, P[0], P[1], P[2], N, Z, Z, Z); else if (Edge > 0) Add(R, A, B, C, N, { Edge, Own }, { Edge, Own }, { Edge, Own }); }); }
	Panes->SetMesh(MoveTemp(M)); Rims->SetVisibility(Stay > 0); if (Stay > 0) Rims->SetMesh(MoveTemp(R));
}
/** What has broken out of them, on its way down or lying on the floor. */
void FHaldenLoose::Shards()
{
	const hw::Panes& G = Things->panes; if (G.bits.empty()) { if (Flying->IsVisible()) Flying->SetVisibility(false); bFlew = true; return; } if (!G.live && !bFlew) return; bFlew = G.live; FDynamicMesh3* M = Flying->GetMesh(); if (!M) return; auto* Normals = M->Attributes()->PrimaryNormals(); const FVector None = FVector::ZeroVector;
	for (int32 i = 0; i < hw::Panes::FLY; i++)
	{
		FVector P[3] = {}; const bool bHere = i < int32(G.bits.size()); if (bHere) { const hw::Panes::Bit& B = G.bits[size_t(i)]; for (int32 k = 0; k < 3; k++) P[k] = Halden::Spot(B.p + B.q * B.t[size_t(k)]); } int32 T = i * FACES;
		Splinter(P, [&](FVector A, FVector B, FVector C, const FVector& N, float) { if (bHere && ((C - A).Cross(B - A) | N) < 0) Swap(B, C); const FIndex3i V = M->GetTriangle(T), E = Normals->GetTriangle(T); T++; M->SetVertex(V.A, bHere ? A : None); M->SetVertex(V.B, bHere ? B : None); M->SetVertex(V.C, bHere ? C : None); const FVector3f F(N); Normals->SetElement(E.A, F); Normals->SetElement(E.B, F); Normals->SetElement(E.C, F); });
	}
	if (!Flying->IsVisible()) { Flying->SetVisibility(true); Flying->NotifyMeshUpdated(); } else Flying->FastNotifyPositionsUpdated(true);
}

// ------------------------------------------------------------------ each picture
void FHaldenLoose::Place(FGun& G, const hw::Thing& X)
{
	const hw::M4 M = X.model(); const hw::Q4 I; auto Put = [&](int32 i, const hw::M4& At) { if (i < G.Bits.Num() && G.Bits[i]) { G.Bits[i]->SetWorldTransform(Halden::Set(At)); if (Light) Light(G.Bits[i], Halden::Spot(X.p) + FVector(0, 0, 30)); } }; if (G.Kind == PistolMag || G.Kind == RifleMag || G.Kind == Shell) { Put(0, M); return; }
	if (G.Kind == Pistol) { for (int32 i = 0; i < 5; i++) Put(i, M * hw::M4::comp(Home[i], I)); Put(5, M); return; }
	if (G.Kind == Shotgun) { const hw::pump::Shotgun S; for (int32 i = 0; i < Halden::FShotgun::LYING; i++) { hw::M4 To; Pump->At(i, S, To); Put(i, M * To); } Put(Halden::FShotgun::LYING, M); return; }
	const hw::rifle::Rifle R; for (int32 i = 0; i < Halden::FRifle::LYING; i++) { hw::M4 To; Long->At(i, R, To); Put(i, M * To); } Put(Halden::FRifle::LYING, M);
}
void FHaldenLoose::Show(int32 Yours)
{
	auto Same = [](const hw::V3& A, const hw::V3& B, const hw::Q4& P, const hw::Q4& Q) { return A.x == B.x && A.y == B.y && A.z == B.z && P.x == Q.x && P.y == Q.y && P.z == Q.z && P.w == Q.w; };
	for (FProp& P : Props) { const hw::Thing& X = *P.Of; if (Same(P.P, X.p, P.Q, X.q)) continue; if (!P.bMoved) { P.bMoved = true; Woken++; } P.P = X.p; P.Q = X.q; P.C->SetWorldTransform(FTransform(Halden::Turn(X.q), Halden::Spot(X.p - X.q * X.mid), P.Scale)); if (Light) Light(P.C, Halden::Spot(X.p)); }

	for (FGun& G : Guns) G.bUsed = false;
	for (auto& U : Things->all)
	{
		const hw::Thing& X = *U; if (!X.dropped) continue; FGun* G = Guns.FindByPredicate([&](const FGun& A) { return A.Id == X.id; }); const EKind Kind = X.name == "gun" ? Pistol : X.name == "rifle" ? Rifle : X.name == "box" ? RifleMag : X.name == "shotgun" ? Shotgun : X.name == "shell" ? Shell : PistolMag; const bool bNew = !G;
		if (bNew) { Dropped++; G = Guns.FindByPredicate([&](const FGun& A) { return A.Id < 0 && A.Kind == Kind; }); }
		if (!G) { G = &Guns.AddDefaulted_GetRef(); G->Kind = Kind; TArray<UStaticMesh*> Of; if (Kind == Pistol) Of.Append(Parts, 6); else if (Kind == Rifle) { Of.Append(Bits, Halden::FRifle::LYING); Of.Add(Taped); } else if (Kind == Shotgun) { Of.Append(Pumped, Halden::FShotgun::LYING); Of.Add(Pumped[Halden::FShotgun::Light]); } else Of.Add(Kind == Shell ? Pumped[Halden::FShotgun::Round] : Kind == RifleMag ? Bits[Halden::FRifle::Mag] : Parts[4]); for (UStaticMesh* S : Of) { UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner); C->SetMobility(EComponentMobility::Movable); C->SetupAttachment(Under); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetStaticMesh(S); C->SetBoundsScale(2.f); C->bAffectDynamicIndirectLighting = false; C->RegisterComponent(); Owner->AddInstanceComponent(C); G->Bits.Add(C); } }
		G->bUsed = true; if (bNew) { G->Id = X.id; for (int32 i = 0; i < G->Bits.Num(); i++) G->Bits[i]->SetVisibility((i + 1 < G->Bits.Num() || G->Bits.Num() == 1 || X.id == Yours) && (Kind != Shotgun || i < Halden::FShotgun::Side || i >= Halden::FShotgun::Round || i - Halden::FShotgun::Side < X.left)); } // the lamp is the last of them; and only the shells that are still on its side
		if (bNew || !Same(G->P, X.p, G->Q, X.q)) { G->P = X.p; G->Q = X.q; Place(*G, X); }
	}
	for (FGun& G : Guns) if (!G.bUsed && G.Id >= 0) { G.Id = -1; for (UStaticMeshComponent* C : G.Bits) C->SetVisibility(false); }

	{ int32 Gone = 0; for (const hw::Panes::Pane& P : Things->panes.list) Gone += P.gone; Broken = FMath::Max(Broken, Gone); } Windows(); Shards();
	if (Webs) { uint32 H = 0; for (const hw::Panes::Mark& K : Things->panes.marks) H = HashCombine(H, K.on ? GetTypeHash(Halden::Way(K.p)) : 7u); if (H != Marked) { Marked = H; TArray<FTransform> L; for (const hw::Panes::Mark& K : Things->panes.marks) { const FVector N = K.alongX ? FVector(1, 0, 0) : FVector(0, 1, 0), U = FVector::UpVector * FMath::Cos(K.roll) + N.Cross(FVector::UpVector) * FMath::Sin(K.roll); L.Add(K.on ? FTransform(FRotationMatrix::MakeFromXZ(U, N).ToQuat(), Halden::Spot(K.p), FVector(K.s, K.s, 1.0)) : FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector)); } Webs->BatchUpdateInstancesTransforms(0, L, false, true, true); } }
	for (int32 i = 0; i < Cards.Num(); i++) { const hw::Papers::Sheet& S = Papers->list[size_t(i)]; const FVector P = Halden::Spot(S.p); if (S.down && P == Was[i]) continue; Was[i] = P; Cards[i]->SetWorldLocationAndRotation(P, Halden::Turn(S.q)); if (Light) Light(Cards[i], P + FVector(0, 0, 30)); }
}
void FHaldenLoose::Tell() const { UE_LOG(LogHaldenLoose, Display, TEXT("Loose: %d of %d things have moved, %d guns and magazines dropped, up to %d panes gone at once; the slowest picture took %.2f ms to work out"), Woken, Props.Num(), Dropped, Broken, Worst); }
