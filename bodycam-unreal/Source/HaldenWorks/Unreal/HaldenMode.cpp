#include "HaldenMode.h"
#include "HaldenBody.h"
#include "HaldenBridge.h"
#include "HaldenLens.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "AssetCompilingManager.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "RenderCore.h"
#include "DynamicRHI.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogHalden, Log, All);

/** In the editor these files are where they were made; a packaged game carries a copy along. */
static FString DataFile(const TCHAR* Name) { const FString Made = FPaths::ProjectDir() / TEXT("Import") / Name; return FPaths::FileExists(Made) ? Made : FPaths::ProjectContentDir() / TEXT("HaldenData") / Name; }
static hw::Json ReadJson(const TCHAR* Name) { FString S; if (!FFileHelper::LoadFileToString(S, *DataFile(Name))) UE_LOG(LogHalden, Error, TEXT("Cannot read %s"), *DataFile(Name)); return hw::Json::parse(std::string(TCHAR_TO_UTF8(*S))); }

// ------------------------------------------------------------------ what the core asks of the engine
struct FHaldenHost : hw::Host
{
	AActor* Me = nullptr;
	virtual hw::Hit ray(const hw::V3& O, const hw::V3& D, double Reach) override
	{
		hw::Hit Out; FHitResult H; FCollisionQueryParams Q(SCENE_QUERY_STAT(HaldenRay), true, Me); Q.bReturnPhysicalMaterial = false; const FVector A = Halden::Spot(O);
		if (!Me || !Me->GetWorld()->LineTraceSingleByChannel(H, A, A + Halden::Way(D) * Reach * 100.0, ECC_Visibility, Q)) return Out;
		Out.yes = true; Out.t = H.Distance * 0.01; Out.p = Halden::Spot(H.ImpactPoint); Out.n = Halden::Way(FVector(H.ImpactNormal)); if (const UPrimitiveComponent* C = H.GetComponent()) if (C->ComponentTags.Num()) Out.surface = TCHAR_TO_UTF8(*C->ComponentTags[0].ToString()); return Out;
	}
};
struct FHaldenRules : hw::Game
{
	using hw::Game::Game;
	virtual void bullet(const hw::V3& O, const hw::V3& D, hw::Person& From) override
	{
		hw::Hit H = host.ray(O, D, 90); const double Reach = H.yes ? H.t : 90; if (doors) for (auto& S : doors->shot(O, D, Reach)) doors->strike(S, D, cam.p); if (H.yes) fx.impact(H, D, &cam.p); (void)From;
	}
};
struct AHaldenDirector::FInside
{
	FHaldenHost Host; hw::Audio Audio; hw::Fx Fx; FHaldenRules Game{ Host, Audio, Fx }; std::unique_ptr<hw::Doors> Doors; std::unique_ptr<hw::Player> Player; FHaldenBody Arms; hw::V3 Home[8]; bool bCut = true, bReady = false, bBaked = false;
	// What the web game baked: the light arriving from six sides, on a grid over the building. Only for the "baked light" setting.
	TArray<uint8> Grid; double GX = 0, GY = 0, DX = 1, DY = 1; int32 NX = 0, NY = 0;
	struct FLamp { FVector At; bool bBright; }; TArray<FLamp> Lamps; double Bright = 0.05;
	/** How much light there is at a place, over all six sides. Dark corridor 0.005, hall 0.02, by the big windows 0.14. */
	double LightAt(const FVector& At) const
	{
		if (Grid.Num() < NX * NY * 72 || NX < 2 || NY < 2) return 0.05; const int32 I = FMath::Clamp(int32(FMath::RoundToInt32((At.X * 0.01 - GX) / DX)), 0, NX - 1), J = FMath::Clamp(int32(FMath::RoundToInt32((-At.Y * 0.01 - GY) / DY)), 0, NY - 1);
		const float* D = reinterpret_cast<const float*>(Grid.GetData()) + (J * NX + I) * 18; double S = 0; for (int32 K = 0; K < 6; K++) S += (0.2126 * D[K * 3] + 0.7152 * D[K * 3 + 1] + 0.0722 * D[K * 3 + 2]) / 6.0; return S;
	}
	void Room(UPrimitiveComponent* On, const FVector& At) const
	{
		if (!bBaked || Grid.Num() < NX * NY * 72 || NX < 2 || NY < 2) return; const double X = FMath::Clamp((At.X * 0.01 - GX) / DX, 0.0, NX - 1.001), Y = FMath::Clamp((-At.Y * 0.01 - GY) / DY, 0.0, NY - 1.001); const int32 I = int32(X), J = int32(Y); const float A = float(X - I), B = float(Y - J); const float* D = reinterpret_cast<const float*>(Grid.GetData());
		const int32 O[4] = { (J * NX + I) * 18, (J * NX + I + 1) * 18, ((J + 1) * NX + I) * 18, ((J + 1) * NX + I + 1) * 18 }; const float W[4] = { (1 - A) * (1 - B), A * (1 - B), (1 - A) * B, A * B };
		float V[20] = {}; for (int32 S = 0; S < 18; S++) for (int32 K = 0; K < 4; K++) V[S] += D[O[K] + S] * W[K]; for (int32 K = 0; K < 5; K++) On->SetCustomPrimitiveDataVector4(K * 4, FVector4(V[K * 4], V[K * 4 + 1], V[K * 4 + 2], V[K * 4 + 3]));
	}
	struct FStop { FString Name; double X, Y, Facing, Pitch; bool bTorch, bAim, bBaked; }; TArray<FStop> Stops; int32 Stop = -1; double Wait = 0; bool bQuit = false; int32 Shots = 0; double Took = 0; int32 Drawn = 0; TArray<FString> Tries; int32 Try = 0;
};

// ------------------------------------------------------------------ mode and keyboard
AHaldenMode::AHaldenMode() { PlayerControllerClass = AHaldenController::StaticClass(); DefaultPawnClass = nullptr; }
void AHaldenMode::StartPlay() { Super::StartPlay(); GetWorld()->SpawnActor<AHaldenDirector>(); }

static AHaldenDirector* Director(const UObject* In) { return Cast<AHaldenDirector>(UGameplayStatics::GetActorOfClass(In, AHaldenDirector::StaticClass())); }
void AHaldenController::BeginPlay() { Super::BeginPlay(); bShowMouseCursor = false; SetInputMode(FInputModeGameOnly()); }
void AHaldenController::HaldenPicture(int32 On) { if (AHaldenDirector* D = Director(this)) D->bPicture = On != 0; }
void AHaldenController::HaldenReal(float Much) { if (AHaldenDirector* D = Director(this)) D->Real = FMath::Clamp(Much, 0.f, 1.f); }
void AHaldenController::HaldenFrames(float PerSecond) { if (AHaldenDirector* D = Director(this)) D->Frames = PerSecond < 5.f ? 0.f : FMath::Min(PerSecond, 120.f); }
void AHaldenController::HaldenLight(int32 Baked) { if (AHaldenDirector* D = Director(this)) D->Light(Baked != 0); }
void AHaldenController::HaldenAt(float X, float Y, float Facing) { if (AHaldenDirector* D = Director(this)) D->StandAt(X, Y, Facing); }
void AHaldenController::HaldenTour() { if (AHaldenDirector* D = Director(this)) D->StartTour(false); }

// ------------------------------------------------------------------ the director
AHaldenDirector::AHaldenDirector()
{
	PrimaryActorTick.bCanEverTick = true; Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); SetRootComponent(Root);
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera")); Camera->SetupAttachment(Root); Camera->bConstrainAspectRatio = false;
	FPostProcessSettings& P = Camera->PostProcessSettings; // the body camera measures light, blooms and tones for itself
	P.bOverride_AutoExposureMethod = true; P.AutoExposureMethod = AEM_Manual; P.bOverride_AutoExposureApplyPhysicalCameraExposure = true; P.AutoExposureApplyPhysicalCameraExposure = false; P.bOverride_AutoExposureBias = true; P.AutoExposureBias = 0.f;
	P.bOverride_BloomIntensity = true; P.BloomIntensity = 0.f; P.bOverride_VignetteIntensity = true; P.VignetteIntensity = 0.f; P.bOverride_LensFlareIntensity = true; P.LensFlareIntensity = 0.f; P.bOverride_SceneFringeIntensity = true; P.SceneFringeIntensity = 0.f;
	P.bOverride_MotionBlurAmount = true; P.MotionBlurAmount = 1.f; P.bOverride_MotionBlurMax = true; P.MotionBlurMax = 5.f; P.bOverride_MotionBlurTargetFPS = true; P.MotionBlurTargetFPS = 60;
	P.bOverride_LumenSceneDetail = true; P.LumenSceneDetail = 2.f; P.bOverride_LumenFinalGatherQuality = true; P.LumenFinalGatherQuality = 1.5f; P.bOverride_LumenReflectionQuality = true; P.LumenReflectionQuality = 1.5f; P.bOverride_LumenMaxTraceDistance = true; P.LumenMaxTraceDistance = 12000.f;

	Arms = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("Arms")); Arms->SetupAttachment(Root); Arms->SetCastShadow(false); Arms->SetCollisionEnabled(ECollisionEnabled::NoCollision); Arms->SetBoundsScale(3.f); Arms->bAffectDynamicIndirectLighting = false;
	Torch = CreateDefaultSubobject<USpotLightComponent>(TEXT("Torch")); Torch->SetupAttachment(Root); Torch->SetMobility(EComponentMobility::Movable); Torch->IntensityUnits = ELightUnits::Candelas; Torch->Intensity = 62.f; Torch->AttenuationRadius = 3400.f; Torch->OuterConeAngle = 26.36f; Torch->InnerConeAngle = 11.86f; Torch->SourceRadius = 0.9f; Torch->LightColor = FColor(0xf2, 0xf6, 0xff); Torch->bUseInverseSquaredFalloff = true; Torch->SetVisibility(false);
}

UStaticMeshComponent* AHaldenDirector::Piece(const TCHAR* Name, const TCHAR* Path, bool bShadow)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this, Name); C->SetMobility(EComponentMobility::Movable); C->SetupAttachment(Root); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(bShadow);
	if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, Path)) C->SetStaticMesh(M); else UE_LOG(LogHalden, Error, TEXT("Missing %s: has the setup run to its end?"), Path);
	C->RegisterComponent(); AddInstanceComponent(C); return C;
}

void AHaldenDirector::BeginPlay()
{
	Super::BeginPlay(); In = MakeShared<FInside>(); In->Host.Me = this; hw::dice.s = FPlatformTime::Cycles();
	TArray<uint8> Raw; if (!FFileHelper::LoadFileToArray(Raw, *DataFile(TEXT("data/people.hwb"))) || !In->Game.people.load(std::vector<uint8_t>(Raw.GetData(), Raw.GetData() + Raw.Num()))) { UE_LOG(LogHalden, Error, TEXT("Cannot read data/people.hwb")); return; }
	const hw::Json Layout = ReadJson(TEXT("data/layout.json")); { const hw::Json& P = Layout["probes"]; In->GX = P["x0"].n(); In->GY = P["y0"].n(); In->DX = P["dx"].n(1); In->DY = P["dy"].n(1); In->NX = int32(P["nx"].n()); In->NY = int32(P["ny"].n()); FFileHelper::LoadFileToArray(In->Grid, *DataFile(TEXT("data/probes.bin"))); for (const hw::Json& L : Layout["lamps"].list) In->Lamps.Add({ FVector(L["x"].n(), -L["y"].n(), L["z"].n()) * 100.0, L["on"].n() == 1 }); } In->Game.world.load(Layout); In->Doors = std::make_unique<hw::Doors>(In->Game, Layout); In->Game.doors = In->Doors.get();
	const auto Body = In->Game.people.bodies.find("Arms"); if (Body == In->Game.people.bodies.end()) { UE_LOG(LogHalden, Error, TEXT("No arms in people.hwb")); return; }
	In->Player = std::make_unique<hw::Player>(In->Game, Body->second); In->Game.me = In->Player.get();

	if (USkeletalMesh* M = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Halden/Gun/SK_Arms.SK_Arms"))) { Arms->SetSkinnedAssetAndUpdate(M); In->Arms.Bind(Arms, In->Player->rig); UE_LOG(LogHalden, Display, TEXT("Arms: %d bones the core does not know, joints off by at most %.2f cm"), In->Arms.Unknown, In->Arms.Off); if (In->Arms.Off > 1.0) UE_LOG(LogHalden, Error, TEXT("The arms came in turned or scaled wrongly")); } else UE_LOG(LogHalden, Error, TEXT("Missing SK_Arms"));
	const hw::Json Pistol = ReadJson(TEXT("gun/pistol.json")); const char* Parts[6] = { "Body", "Slide", "Hammer", "Trigger", "Mag", "Round" };
	for (int32 i = 0; i < 6; i++) { const FString N = UTF8_TO_TCHAR(Parts[i]); Gun.Add(Piece(*(TEXT("Pistol_") + N), *FString::Printf(TEXT("/Game/Halden/Gun/SM_Pistol_%s.SM_Pistol_%s"), *N, *N), false)); const hw::Json& H = Pistol["parts"][Parts[i]]["home_cm"]; In->Home[i] = hw::V3(H[0].n(), H[2].n(), H[1].n()) * 0.01; }
	Gun.Add(Piece(TEXT("Pistol_Light"), TEXT("/Game/Halden/Gun/SM_WeaponLight.SM_WeaponLight"), false)); Gun.Add(Piece(TEXT("Pistol_HeldMag"), TEXT("/Game/Halden/Gun/SM_Pistol_Mag.SM_Pistol_Mag"), false));
	Glass = Gun[6]->CreateDynamicMaterialInstance(1);
	for (UStaticMeshComponent* C : Gun) { C->SetBoundsScale(3.f); C->bAffectDynamicIndirectLighting = false; }
	for (auto& L : In->Doors->all) { const FString N = UTF8_TO_TCHAR(L->mesh.c_str()); UStaticMeshComponent* C = Piece(*N, *FString::Printf(TEXT("/Game/Halden/Level/%s.%s"), *N, *N), true); C->ComponentTags.Add(TEXT("door")); Leaves.Add(C); }
	Shared = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Halden/Mat/MPC_Halden.MPC_Halden"));

	In->bReady = true; StandAt(0.4, -4.2, 0); if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->SetViewTarget(this); AddTickPrerequisiteActor(PC); }
	Light(FParse::Param(FCommandLine::Get(), TEXT("HaldenBaked"))); if (FParse::Param(FCommandLine::Get(), TEXT("HaldenTour"))) StartTour(true);
	UE_LOG(LogHalden, Display, TEXT("Halden Works is running: %d doors, %d people in the file"), (int32)In->Doors->all.size(), (int32)In->Game.people.bodies.size());
}
void AHaldenDirector::EndPlay(const EEndPlayReason::Type Why) { FHaldenLens Off; Off.bOn = false; FHaldenLens::Set(Off); In.Reset(); Super::EndPlay(Why); }

void AHaldenDirector::StandAt(double X, double Y, double FacingDeg, double PitchDeg)
{
	if (!In || !In->bReady) return; In->Player->reset(hw::V3(X, 0, -Y), FMath::DegreesToRadians(FacingDeg)); In->Player->pitch = In->Player->aimPitch = FMath::DegreesToRadians(PitchDeg); In->bCut = true;
}

/** Live light, or what was baked for the web game: the second one is for comparing, and for laptops that cannot keep up with the first. */
void AHaldenDirector::Light(bool bBaked)
{
	auto Set = [](const TCHAR* Name, int32 V) { if (IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(Name)) C->Set(V, ECVF_SetByGameOverride); };
	if (In) In->bBaked = bBaked; Set(TEXT("r.DynamicGlobalIlluminationMethod"), bBaked ? 0 : 1); Set(TEXT("r.ReflectionMethod"), bBaked ? 2 : 1); if (Shared) UKismetMaterialLibrary::SetScalarParameterValue(this, Shared, TEXT("Baked"), bBaked ? 1.f : 0.f);
	for (TActorIterator<AActor> It(GetWorld()); It; ++It) { if (USkyLightComponent* S = It->FindComponentByClass<USkyLightComponent>()) { S->SetVisibility(!bBaked); if (!bBaked) S->RecaptureSky(); } if (It->ActorHasTag(TEXT("LampLight"))) It->SetActorHiddenInGame(bBaked); }
}

void AHaldenDirector::Tick(float Dt)
{
	Super::Tick(Dt); if (!In || !In->bReady) return; const float Step = FMath::Min(Dt, 0.05f); FInside& I = *In; hw::Input K;
	APlayerController* PC = GetWorld()->GetFirstPlayerController(); if (PC && PC->GetViewTarget() != this) PC->SetViewTarget(this);
	if (PC && I.Stop < 0)
	{
		auto Down = [&](const FKey& A, const FKey& B) { return PC->IsInputKeyDown(A) || PC->IsInputKeyDown(B); }; auto Tap = [&](const FKey& A) { return PC->WasInputKeyJustPressed(A); }; float MX = 0.f, MY = 0.f; PC->GetInputMouseDelta(MX, MY);
		K.moveX = (Down(EKeys::D, EKeys::Right) ? 1 : 0) - (Down(EKeys::A, EKeys::Left) ? 1 : 0); K.moveY = (Down(EKeys::W, EKeys::Up) ? 1 : 0) - (Down(EKeys::S, EKeys::Down) ? 1 : 0); K.lean = (PC->IsInputKeyDown(EKeys::E) ? 1 : 0) - (PC->IsInputKeyDown(EKeys::Q) ? 1 : 0); K.sprint = Down(EKeys::LeftShift, EKeys::RightShift);
		if (FMath::Abs(MX) < 400.f && FMath::Abs(MY) < 400.f) { K.lookX = MX * 0.0019; K.lookY = -MY * 0.0019; } K.fire = PC->IsInputKeyDown(EKeys::LeftMouseButton) || Tap(EKeys::LeftMouseButton); K.aim = PC->IsInputKeyDown(EKeys::RightMouseButton); K.next = Tap(EKeys::LeftMouseButton);
		K.reload = Tap(EKeys::R); K.check_ = Tap(EKeys::G); K.torch = Tap(EKeys::F); K.crouch = Tap(EKeys::C); K.shout = Tap(EKeys::T) || Tap(EKeys::SpaceBar); K.use = Down(EKeys::T, EKeys::SpaceBar); K.board = PC->IsInputKeyDown(EKeys::Tab);
	}
	else if (I.Stop >= 0 && I.Stop < I.Stops.Num()) K.aim = I.Stops[I.Stop].bAim;
	// The order of the web game: clock, you, doors, then what the picture remembers of flashes and blows.
	hw::Game& G = I.Game; G.time += Step; G.ring(); I.Player->update(Step, K); I.Doors->update(Step); G.pipe.glitch = hw::damp(G.pipe.glitch, 0, 5, Step); G.pipe.flash = hw::damp(G.pipe.flash, 0, 26, Step); G.pipe.dazed = hw::damp(G.pipe.dazed, 0, 4.6, Step);
	Show(Step); Lens(Step); if (I.Stop >= 0) Tour(Dt);
}

void AHaldenDirector::Show(float Dt)
{
	FInside& I = *In; hw::Player& P = *I.Player; const FVector Eye = Halden::Spot(I.Game.cam.p); Camera->SetWorldLocationAndRotation(Eye, Halden::View(I.Game.cam.q));
	if (const UGameViewportClient* V = GetWorld()->GetGameViewport()) { FVector2D S; V->GetViewportSize(S); if (S.X > 1 && S.Y > 1) { const double A = S.X / S.Y, Up = FMath::Min(FMath::DegreesToRadians(80.0), 2.0 * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(118.0) / 2.0) / A)), Wide = 2.0 * FMath::Atan(FMath::Tan(Up / 2.0) * A); Camera->SetFieldOfView(float(FMath::RadiansToDegrees(Wide))); } }

	Arms->SetVisibility(P.showArms); if (P.showArms) I.Arms.Pose(P.rig, Eye);
	const hw::Pistol& W = P.gun; const hw::V3 One(1, 1, 1); auto Put = [&](int32 i, const hw::M4& M, bool bSee) { Gun[i]->SetVisibility(bSee && P.showArms); if (bSee && P.showArms) Gun[i]->SetWorldTransform(Halden::Set(M)); }; const hw::V3 Across(0, 0, 1);
	Put(0, P.gunM * hw::M4::comp(I.Home[0], hw::Q4()), true); Put(1, P.gunM * hw::M4::comp(I.Home[1] + hw::V3(-W.back(), 0, 0), hw::Q4()), true); Put(2, P.gunM * hw::M4::comp(I.Home[2], hw::Q4::axis(Across, W.hammer())), true); Put(3, P.gunM * hw::M4::comp(I.Home[3], hw::Q4::axis(Across, W.trigger())), true);
	Put(4, P.gunM * hw::M4::comp(I.Home[4], hw::Q4()), W.mag); Put(5, P.gunM, W.round); Put(6, P.gunM, true); Put(7, P.heldM, P.held);

	if (P.showArms) { I.Room(Arms, Eye); for (UStaticMeshComponent* C : Gun) I.Room(C, Eye); } if (Glass) Glass->SetScalarParameterValue(TEXT("Glow"), P.torch.on ? 1250.f : 0.f);
	Torch->SetVisibility(P.torch.on); if (P.torch.on) Torch->SetWorldLocationAndRotation(Halden::Spot(P.torch.pos), FRotationMatrix::MakeFromX(Halden::Way(P.torch.dir)).ToQuat());
	for (int32 i = 0; i < Leaves.Num(); i++) { const hw::Leaf& L = *I.Doors->all[(size_t)i]; Leaves[i]->SetWorldLocationAndRotation(FVector(L.x, -L.y, 0) * 100.0, FRotator(0.0, -FMath::RadiansToDegrees(L.angle()), 0.0)); I.Room(Leaves[i], FVector(L.x, -L.y, 1.0) * 100.0); }
}

void AHaldenDirector::Lens(float Dt)
{
	FInside& I = *In; const hw::Pipe& P = I.Game.pipe; FHaldenLens L; L.bOn = bPicture; L.bGauge = bGauge; L.bCut = I.bCut; I.bCut = false; L.Time = float(I.Game.time); L.Dt = Dt; L.Dazed = float(P.dazed); L.Glitch = float(P.glitch); L.Flash = float(P.flash); L.Smudge = float(P.smudge);
	L.Cover = FVector3f(P.cover.x, P.cover.y, P.cover.z); L.Band = FVector3f(P.band0, P.band1, P.band ? 1 : 0); L.FaceN = FMath::Min(P.faceN, 11); auto Four = [](const hw::Pipe::V4& V) { return FVector4f(V.x, V.y, V.z, V.w); }; for (int32 i = 0; i < 12; i++) L.Drops[i] = Four(P.drops[i]); for (int32 i = 0; i < 11; i++) L.Faces[i] = Four(P.faces[i]);
	L.Real = Real; L.Every = Frames > 0.f ? 1.f / Frames : 0.f; const FVector Eye = Halden::Spot(I.Game.cam.p); double Beat = 0; for (const FInside::FLamp& Lamp : I.Lamps) Beat += (Lamp.bBright ? 0.05 : 0.02) / (1.0 + FVector::DistSquared(Lamp.At, Eye) / (300.0 * 300.0));
	I.Bright = hw::damp(I.Bright, FMath::Max(I.LightAt(Eye), I.Player->torch.on ? 0.02 : 0.0), 3.0, Dt); L.Mains = FVector3f(float(FMath::Min(Beat / (1.0 + 20.0 * I.Bright), 0.05)), float(FMath::Frac(0.13 * I.Game.time)), 2.4f);
	// A camera without an iris takes light by the length of the shutter: a thirtieth of a second in the dark corridor, a few hundredths of that by the windows.
	FPostProcessSettings& P2 = Camera->PostProcessSettings; const double Open = FMath::Clamp(0.0075 / FMath::Max(I.Bright, 0.001), 0.10, 1.0); P2.MotionBlurTargetFPS = Real > 0.f ? 30 : 60; P2.MotionBlurAmount = Real > 0.f ? float(FMath::Lerp(1.0, Open, double(Real))) : 1.f; P2.MotionBlurMax = Real > 0.f ? 8.f : 5.f;
	I.Game.pipe.band = false; FHaldenLens::Set(L);
}

// ------------------------------------------------------------------ a walk through the building that photographs itself, to be laid beside the same places in the web game (Reference/)
void AHaldenDirector::StartTour(bool bQuitAfter)
{
	if (!In || !In->bReady) return; const hw::Json J = ReadJson(TEXT("data/tour.json")); In->Stops.Reset();
	for (const hw::Json& S : J["stops"].list) In->Stops.Add({ FString(UTF8_TO_TCHAR(S["name"].str.c_str())), S["x"].n(), S["y"].n(), S["facing"].n(), S["pitch"].n(), S["torch"].n() > 0, S["aim"].n() > 0, S["baked"].n() > 0 });
	In->Tries.Reset(); if (FParse::Param(FCommandLine::Get(), TEXT("HaldenTry"))) FFileHelper::LoadFileToStringArray(In->Tries, *(FPaths::ProjectSavedDir() / TEXT("try.txt"))); // one experiment a line, console commands split by ;
	In->Stop = -1; In->bQuit = bQuitAfter; In->Wait = 0; if (In->Stops.Num()) { In->Stop = 0; In->Wait = -1; }
}
void AHaldenDirector::Tour(float Dt)
{
	FInside& I = *In; if (I.Stop >= I.Stops.Num()) { I.Stop = -1; Light(false); UE_LOG(LogHalden, Display, TEXT("Tour done: Saved/HaldenTour")); if (I.bQuit) UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false); return; }
	const FInside::FStop& S = I.Stops[I.Stop]; if (I.Wait < 0) { StandAt(S.X, S.Y, S.Facing, S.Pitch); I.Player->setTorch(S.bTorch, true); Light(S.bBaked); I.Wait = 0; I.Shots = 0; Real = 0.f; return; }
	if (FAssetCompilingManager::Get().GetNumRemainingAssets() > 0) { I.Wait = FMath::Min(I.Wait, 0.0); return; } // Unreal is still translating materials: grey stand-ins make no picture
	I.Wait += Dt; if (I.Wait > 1.0) { I.Took += Dt; I.Drawn++; } const double Settle = I.Stop == 0 ? 12.0 : 4.0; auto Shoot = [&](const TCHAR* End) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("HaldenTour") / (S.Name + End), false, false); };
	// From every place: with the camera of the web game, for comparing, the light itself as numbers, everything on, and with -HaldenGauge the light the web game had there.
	static const bool bWeb = FParse::Param(FCommandLine::Get(), TEXT("HaldenGauge")); const double T = I.Wait - Settle; auto Now = [&](int32 Step, double At) { if (I.Shots != Step || T < At) return false; I.Shots++; return true; };
	if (Now(0, 0.0)) { Shoot(TEXT(".png")); UE_LOG(LogHalden, Display, TEXT("%s: %.1f frames a second; game %.1f ms, drawing orders %.1f and %.1f ms, graphics card %.1f ms"), *S.Name, I.Drawn / FMath::Max(I.Took, 0.001), FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(GRHIThreadTime), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0))); I.Took = 0; I.Drawn = 0; }
	if (Now(1, 0.3)) bGauge = true; if (Now(2, 0.5)) Shoot(TEXT("_light.png")); if (Now(3, 0.8)) { bGauge = false; Real = 1.f; } if (Now(4, 2.8)) Shoot(TEXT("_real.png"));
	if (Now(5, 3.2)) { if (bWeb) { Light(true); bGauge = true; } else I.Shots = 8; } if (Now(6, 4.2)) Shoot(TEXT("_web.png")); if (Now(7, 4.6)) bGauge = false;
	if (I.Shots == 8) { if (I.Try >= I.Tries.Num()) { I.Try = 0; I.Stop++; I.Wait = -1; return; } Light(false); TArray<FString> Do; I.Tries[I.Try].ParseIntoArray(Do, TEXT(";")); for (const FString& C : Do) if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) PC->ConsoleCommand(C.TrimStartAndEnd(), true); Real = 1.f; I.Shots = 9; I.Wait = Settle; I.Took = 0; I.Drawn = 0; return; }
	if (Now(9, 2.6)) { UE_LOG(LogHalden, Display, TEXT("%s: %.1f frames a second with %s"), *S.Name, I.Drawn / FMath::Max(I.Took, 0.001), *I.Tries[I.Try]); Shoot(*FString::Printf(TEXT("_t%d.png"), I.Try)); } if (Now(10, 2.9)) bGauge = true; if (Now(11, 3.1)) Shoot(*FString::Printf(TEXT("_t%d_light.png"), I.Try)); if (Now(12, 3.4)) { bGauge = false; I.Try++; I.Shots = 8; }
}
