#include "HaldenMode.h"
#include "HaldenAir.h"
#include "HaldenCrew.h"
#include "HaldenHud.h"
#include "HaldenLamps.h"
#include "HaldenLens.h"
#include "HaldenLoose.h"
#include "HaldenRifle.h"
#include "HaldenScope.h"
#include "HaldenSound.h"
#include "Camera/CameraComponent.h"
#include "Components/DecalComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "AssetCompilingManager.h"
#include "ContentStreaming.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureLightProfile.h"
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
	AActor* Me = nullptr; hw::Loose* Things = nullptr; hw::Papers* Papers = nullptr; FHaldenLamps* Lamps = nullptr; hw::Game* Game = nullptr;
	virtual hw::Hit things(const hw::V3& O, const hw::V3& D, double Reach) override { return Things ? Things->shot(O, D, Reach) : hw::Hit(); }
	virtual void strike(const hw::Hit& H, const hw::V3& D, double K) override { if (Things) Things->strike(H, D, K); }
	virtual void struck(const hw::Hit& H, const hw::V3& D) override { if (Lamps && Game) Lamps->Struck(H, D, *Game); }
	virtual void panes(const hw::V3& O, const hw::V3& D, double Reach) override { if (Things) Things->panes.cross(O, D, Reach); }
	virtual double walk(const hw::V3& P, const hw::V3& V, double Dt) override { return Things ? Things->walk(P, V, Dt) : 0.0; }
	virtual void fall(hw::Ragdoll& R, double) override { if (Things) Things->fall(R); }
	virtual void blast(const hw::V3& P) override { if (Things) Things->blast(P); if (Lamps) Lamps->Hung.push(P, 26, 6); }
	virtual int drop(const char* What, const hw::M4& At, const hw::V3& V) override { return Things ? Things->drop(At, V, std::string(What)).id : -1; }
	virtual bool where(int Id, hw::M4& At) override { const hw::Thing* X = Things ? Things->find(Id) : nullptr; if (X) At = X->model(); return X != nullptr; }
	virtual void gust(const hw::V3& P, double Reach, double Speed) override { if (Papers) Papers->push(P, Reach, Speed); }
	virtual void sweep(hw::Leaf& L) override { if (Things) Things->sweep(L); }
	virtual void tidy() override { if (Things) Things->reset(); if (Lamps) Lamps->Hung.reset(); }
	virtual hw::Hit ray(const hw::V3& O, const hw::V3& D, double Reach) override
	{
		hw::Hit Out; FHitResult H; FCollisionQueryParams Q(SCENE_QUERY_STAT(HaldenRay), true, Me); Q.bReturnPhysicalMaterial = false; const FVector A = Halden::Spot(O);
		if (!Me || !Me->GetWorld()->LineTraceSingleByChannel(H, A, A + Halden::Way(D) * Reach * 100.0, ECC_Visibility, Q)) return Out;
		Out.yes = true; Out.t = H.Distance * 0.01; Out.p = Halden::Spot(H.ImpactPoint); Out.n = Halden::Way(FVector(H.ImpactNormal)); if (const UPrimitiveComponent* C = H.GetComponent()) if (C->ComponentTags.Num()) Out.surface = TCHAR_TO_UTF8(*C->ComponentTags[0].ToString()); return Out;
	}
};
struct AHaldenDirector::FInside
{
	FHaldenHost Host; TSharedRef<hw::Sound, ESPMode::ThreadSafe> Audio = MakeShared<hw::Sound, ESPMode::ThreadSafe>(48000.0); hw::Air Fx; hw::Rules Game{ Host, *Audio, Fx }; hw::Voices Mouths{ Game, *Audio }; std::vector<hw::V3> Hum; const hw::Zone* Zone = nullptr; double Cover = 0; FHaldenAir Air; std::unique_ptr<hw::Doors> Doors; hw::Player* Player = nullptr; FHaldenBody Arms; FHaldenCrew Crew; FHaldenLoose Loose; FHaldenLamps Lights; Halden::FRifle Long; Halden::FShotgun Pump; FHaldenScope Scope; FHaldenDesk Desk; TSharedPtr<SHaldenSheet> Sheet; std::vector<std::unique_ptr<hw::Body>> Waiting; // behind the menu
	std::map<const hw::Body*, double> Seen; double Loaded = 0; int32 WatchAt = -1; double WatchT = 0; bool bStart = false; const hw::Person* Close = nullptr; double Side = 0; hw::V3 MarkAt, MarkOut; bool bMark = false, bFollow = false; int32 Flashes = 0, ShotAt = -1, Round = -1; double Rest = 0, Held = 0, Proof0 = -1; bool bProof = false; hw::V3 ProofAt; double ProofYaw = 0; bool Prove(hw::Input& K); // of the match that photographs itself
	struct FDriver { size_t K = 0, At = 0; int32 Goal = -1, N = 0; hw::World::Path Way; } Driver; hw::Input Drive(); void Beside(); hw::V3 Home[8]; bool bCut = true, bReady = false, bBaked = false;
	// What the web game baked: the light arriving from six sides, on a grid over the building. Only for the "baked light" setting.
	TArray<uint8> Grid; double GX = 0, GY = 0, DX = 1, DY = 1; int32 NX = 0, NY = 0;
	struct FLamp { FVector At; bool bBright; }; TArray<FLamp> Lamps; double Bright = 0.05;
	/** How much light there is at a place, over all six sides. Dark corridor 0.005, hall 0.02, by the big windows 0.14. */
	double LightAt(const FVector& At) const
	{
		if (Grid.Num() < NX * NY * 72 || NX < 2 || NY < 2) return 0.05; const int32 I = FMath::Clamp(int32(FMath::RoundToInt32((At.X * 0.01 - GX) / DX)), 0, NX - 1), J = FMath::Clamp(int32(FMath::RoundToInt32((-At.Y * 0.01 - GY) / DY)), 0, NY - 1);
		const float* D = reinterpret_cast<const float*>(Grid.GetData()) + (J * NX + I) * 18; double S = 0; for (int32 K = 0; K < 6; K++) S += (0.2126 * D[K * 3] + 0.7152 * D[K * 3 + 1] + 0.0722 * D[K * 3 + 2]) / 6.0; return S;
	}
	/** The same with its colour, for smoke and drops. */
	hw::V3 Glow(const hw::V3& At) const
	{
		if (Grid.Num() < NX * NY * 72 || NX < 2 || NY < 2) return hw::V3(0.05, 0.05, 0.05); const int32 I = FMath::Clamp(int32(FMath::RoundToInt32((At.x - GX) / DX)), 0, NX - 1), J = FMath::Clamp(int32(FMath::RoundToInt32((-At.z - GY) / DY)), 0, NY - 1);
		const float* D = reinterpret_cast<const float*>(Grid.GetData()) + (J * NX + I) * 18; hw::V3 S; for (int32 K = 0; K < 6; K++) S = S + hw::V3(D[K * 3], D[K * 3 + 1], D[K * 3 + 2]) * (1.0 / 6.0); return S;
	}
	/** For the tour: a round of which only two are there, you and one on the floor in front of you who is not dead. */
	hw::Body* Lying = nullptr; hw::V3 Ours, Theirs; bool bAsked = false; void Stage(bool bFriend, double X, double Y, double Facing); void Over(hw::Input& K);
	void Room(UPrimitiveComponent* On, const FVector& At) const
	{
		if (!bBaked || Grid.Num() < NX * NY * 72 || NX < 2 || NY < 2) return; const double X = FMath::Clamp((At.X * 0.01 - GX) / DX, 0.0, NX - 1.001), Y = FMath::Clamp((-At.Y * 0.01 - GY) / DY, 0.0, NY - 1.001); const int32 I = int32(X), J = int32(Y); const float A = float(X - I), B = float(Y - J); const float* D = reinterpret_cast<const float*>(Grid.GetData());
		const int32 O[4] = { (J * NX + I) * 18, (J * NX + I + 1) * 18, ((J + 1) * NX + I) * 18, ((J + 1) * NX + I + 1) * 18 }; const float W[4] = { (1 - A) * (1 - B), A * (1 - B), (1 - A) * B, A * B };
		float V[20] = {}; for (int32 S = 0; S < 18; S++) for (int32 K = 0; K < 4; K++) V[S] += D[O[K] + S] * W[K]; for (int32 K = 0; K < 5; K++) On->SetCustomPrimitiveDataVector4(K * 4, FVector4(V[K * 4], V[K * 4 + 1], V[K * 4 + 2], V[K * 4 + 3]));
	}
	~FInside() { Host.Things = nullptr; Host.Papers = nullptr; Host.Lamps = nullptr; }
	struct FStop { FString Name; double X, Y, Facing, Pitch; bool bTorch, bAim, bBaked; int32 Shoot; bool bKeep; int32 Bullets; int32 Arm; FString Play; }; int32 Seq = -1; TArray<FStop> Stops; int32 Stop = -1; double Wait = 0; bool bQuit = false; int32 Shots = 0; double Took = 0; int32 Drawn = 0; TArray<FString> Tries; int32 Try = 0;
};

// ------------------------------------------------------------------ mode and keyboard
AHaldenMode::AHaldenMode() { PlayerControllerClass = AHaldenController::StaticClass(); DefaultPawnClass = nullptr; }
void AHaldenMode::StartPlay() { Super::StartPlay(); GetWorld()->SpawnActor<AHaldenDirector>(); }

static AHaldenDirector* Director(const UObject* In) { return Cast<AHaldenDirector>(UGameplayStatics::GetActorOfClass(In, AHaldenDirector::StaticClass())); }
void AHaldenController::BeginPlay() { Super::BeginPlay(); bShowMouseCursor = false; SetInputMode(FInputModeGameOnly()); }
void AHaldenController::HaldenPicture(int32 On) { if (AHaldenDirector* D = Director(this)) D->bPicture = On != 0; }
void AHaldenController::HaldenReal(float Much) { if (AHaldenDirector* D = Director(this)) D->Real = FMath::Clamp(Much, 0.f, 1.f); }
// The glass of the camera: how much of the room it takes in from top to bottom, and how much it bends straight lines doing so. The web game has 80 and 0.42.
static TAutoConsoleVariable<float> LensHigh(TEXT("Halden.LensHigh"), 85.f, TEXT("Degrees the body camera sees from top to bottom")), LensBend(TEXT("Halden.LensBend"), 0.62f, TEXT("How much the glass of the body camera bends straight lines")), LensRim(TEXT("Halden.LensRim"), 1.3f, TEXT("How much of the inside of the lens shows as a dark round edge: 0 nothing, 1 the corners, 2 a good deal more")),
	LensDark(TEXT("Halden.LensDark"), 0.94f, TEXT("How far the camera opens up in dark rooms: 1 makes every room equally bright, 0.8 leaves them as dark as in the web game")), Bounce(TEXT("Halden.Bounce"), 1.7f, TEXT("How much light the walls and floors give back, 1 to 4")), Leak(TEXT("Halden.Leak"), 0.02f, TEXT("Share of the sky that finds its way into closed rooms"));
void AHaldenController::HaldenFrames(float PerSecond) { if (AHaldenDirector* D = Director(this)) D->Frames = PerSecond < 5.f ? 0.f : FMath::Min(PerSecond, 120.f); }
void AHaldenController::HaldenLight(int32 Baked) { if (AHaldenDirector* D = Director(this)) D->Light(Baked != 0); }
void AHaldenController::HaldenAt(float X, float Y, float Facing) { if (AHaldenDirector* D = Director(this)) D->StandAt(X, Y, Facing); }
void AHaldenController::HaldenWatch() { if (AHaldenDirector* D = Director(this)) D->StartWatch(false); }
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

	Arms = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("Arms")); Arms->SetupAttachment(Root); Arms->SetCastShadow(true); Arms->SetCollisionEnabled(ECollisionEnabled::NoCollision); Arms->SetBoundsScale(3.f); Arms->bAffectDynamicIndirectLighting = false;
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
	{ TArray<uint8> Film; const FString Moves = DataFile(TEXT("data/moves.hwb")); if (FPaths::FileExists(Moves) && FFileHelper::LoadFileToArray(Film, *Moves) && In->Game.people.more(std::vector<uint8_t>(Film.GetData(), Film.GetData() + Film.Num()))) { In->Game.fluid = true; UE_LOG(LogHalden, Display, TEXT("Motion captured soldiers: yes")); } else UE_LOG(LogHalden, Warning, TEXT("No motion captured soldiers: run Tools/moves/moves.ps1")); }
	const hw::Json Layout = ReadJson(TEXT("data/layout.json")); { const hw::Json& P = Layout["probes"]; In->GX = P["x0"].n(); In->GY = P["y0"].n(); In->DX = P["dx"].n(1); In->DY = P["dy"].n(1); In->NX = int32(P["nx"].n()); In->NY = int32(P["ny"].n()); FFileHelper::LoadFileToArray(In->Grid, *DataFile(TEXT("data/probes.bin"))); for (const hw::Json& L : Layout["lamps"].list) { In->Lamps.Add({ FVector(L["x"].n(), -L["y"].n(), L["z"].n()) * 100.0, L["on"].n() == 1 }); if (L["on"].n() != 0) In->Hum.push_back(hw::V3(L["x"].n(), L["z"].n(), -L["y"].n())); } } In->Game.world.load(Layout); In->Doors = std::make_unique<hw::Doors>(In->Game, Layout); In->Game.doors = In->Doors.get();
	const auto Body = In->Game.people.bodies.find("Arms"); if (Body == In->Game.people.bodies.end()) { UE_LOG(LogHalden, Error, TEXT("No arms in people.hwb")); return; }
	hw::Rules& G = In->Game; G.you = std::make_unique<hw::Player>(G, Body->second); In->Player = G.me = G.you.get(); G.you->pose0 = hw::Pose0::vest(); G.you->shell = std::make_unique<hw::Fallen>(G, "Officer", true);
	G.kits[0] = { { "Officer", true, false, 0 }, { "Soldier3", true, true, 0 }, { "Soldier1", true, false, 0 }, { "Soldier2", true, false, 0 } }; G.kits[1] = { { "Soldier3", true, true, 1 }, { "Soldier1", true, false, 1 }, { "Soldier2", true, false, 1 }, { "Soldier3", true, true, 1 }, { "Soldier1", true, false, 1 } };
	G.matchOver = [this](const hw::Match&) { Turn(FHaldenDesk::Report); }; G.tips = [this] { if (In->Game.match && In->Game.match->round == 1) In->Game.caption("", "Tab shows the score and names. Hold it for everyone's numbers.", 6); };
	In->Long.Read(ReadJson(TEXT("gun/rifle.json"))); In->Pump.Read(ReadJson(TEXT("gun/shotgun.json"))); G.you->both = true; In->Crew.Open(this, Root, In->Home, &In->Long, &In->Pump, Keep); In->Crew.Light = [this](UPrimitiveComponent* On, const FVector& At) { In->Room(On, At); };

	if (USkeletalMesh* M = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Halden/Gun/SK_Arms.SK_Arms"))) { Arms->SetSkinnedAssetAndUpdate(M); In->Arms.Bind(Arms, In->Player->rig); UE_LOG(LogHalden, Display, TEXT("Arms: %d bones the core does not know, joints off by at most %.2f cm"), In->Arms.Unknown, In->Arms.Off); if (In->Arms.Off > 1.0) UE_LOG(LogHalden, Error, TEXT("The arms came in turned or scaled wrongly")); } else UE_LOG(LogHalden, Error, TEXT("Missing SK_Arms"));
	const hw::Json Pistol = ReadJson(TEXT("gun/pistol.json")); const char* Parts[6] = { "Body", "Slide", "Hammer", "Trigger", "Mag", "Round" };
	for (int32 i = 0; i < 6; i++) { const FString N = UTF8_TO_TCHAR(Parts[i]); Gun.Add(Piece(*(TEXT("Pistol_") + N), *FString::Printf(TEXT("/Game/Halden/Gun/SM_Pistol_%s.SM_Pistol_%s"), *N, *N), true)); const hw::Json& H = Pistol["parts"][Parts[i]]["home_cm"]; In->Home[i] = hw::V3(H[0].n(), H[2].n(), H[1].n()) * 0.01; }
	Gun.Add(Piece(TEXT("Pistol_Light"), TEXT("/Game/Halden/Gun/SM_WeaponLight.SM_WeaponLight"), false)); Gun.Add(Piece(TEXT("Pistol_HeldMag"), TEXT("/Game/Halden/Gun/SM_Pistol_Mag.SM_Pistol_Mag"), true));
	Glass = Gun[6]->CreateDynamicMaterialInstance(1);
	for (int32 i = 0; i < Halden::FRifle::PARTS; i++) Rifle.Add(Piece(*(FString(TEXT("Rifle_")) + Halden::FRifle::Name(i)), *Halden::FRifle::Path(i), i != Halden::FRifle::Eye && i != Halden::FRifle::Front && i != Halden::FRifle::Light)); RifleGlass = Rifle[Halden::FRifle::Light]->CreateDynamicMaterialInstance(1); Rifle.Add(Piece(TEXT("Rifle_HeldMag"), *Halden::FRifle::Path(Halden::FRifle::Mag), true));
	for (int32 i = 0; i < Halden::FShotgun::PARTS; i++) Shotgun.Add(Piece(*FString::Printf(TEXT("Shotgun_%d_%s"), i, Halden::FShotgun::Name(i)), *Halden::FShotgun::Path(i), i != Halden::FShotgun::Light)); ShotgunGlass = Shotgun[Halden::FShotgun::Light]->CreateDynamicMaterialInstance(1); Shotgun.Add(Piece(TEXT("Shotgun_HeldShell"), *Halden::FShotgun::Path(Halden::FShotgun::Round), true)); for (const auto* L : { &Rifle, &Shotgun }) for (const auto& C : *L) if (!C->GetStaticMesh()) G.you->both = false; // not set up yet: a round with pistols, nobody holds thin air
	if (UMaterialInterface* Knit = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Halden/Mat/MI_Knit.MI_Knit"))) for (int32 i = 0; i < 4; i++) { UStaticMeshComponent* C = Piece(*FString::Printf(TEXT("Cuff_%d"), i), TEXT("/Engine/BasicShapes/Sphere.Sphere"), true); C->SetMaterial(0, Knit); C->SetWorldScale3D(FVector(hw::CUFF[i % 2].x, hw::CUFF[i % 2].z, hw::CUFF[i % 2].y) * 2.0); Cuffs.Add(C); } // that ball is a metre across
	for (const auto* L : { &Gun, &Rifle, &Shotgun, &Cuffs }) for (UStaticMeshComponent* C : *L) { C->SetBoundsScale(3.f); C->bAffectDynamicIndirectLighting = false; }
	{ TArray<UPrimitiveComponent*> Close; Close.Add(Arms.Get()); for (const auto* L : { &Gun, &Rifle, &Shotgun, &Cuffs }) for (UStaticMeshComponent* C : *L) Close.Add(C); In->Scope.Open(this, Root, Rifle[Halden::FRifle::Eye].Get(), Close, Keep); }
	GEngine->Exec(GetWorld(), TEXT("r.SetNearClipPlane 1.0")); // the eyepiece comes within a finger's width of the lens when the rifle kicks
	for (auto& L : In->Doors->all) { const FString N = UTF8_TO_TCHAR(L->mesh.c_str()); UStaticMeshComponent* C = Piece(*N, *FString::Printf(TEXT("/Game/Halden/Level/%s.%s"), *N, *N), true); C->ComponentTags.Add(TEXT("door")); Leaves.Add(C); }
	if (UTextureLightProfile* Beam = LoadObject<UTextureLightProfile>(nullptr, TEXT("/Game/Halden/Light/Torch.Torch")); Beam && Beam->TextureMultiplier > 0.f) { Torch->SetIESTexture(Beam); Torch->SetIntensity(62.f / Beam->TextureMultiplier); UE_LOG(LogHalden, Display, TEXT("Torch beam: %.3f"), Beam->TextureMultiplier); } // a small hot middle, a ring, a dim edge
	Shared = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Halden/Mat/MPC_Halden.MPC_Halden"));

	In->Fx.open(G); In->Fx.bright = [this](const hw::V3& P) { return In->Glow(P); }; In->Fx.soak = [this](hw::Body& B, int Slot, const hw::V3& At, double Wide, const hw::V3& Fall) { In->Crew.Wound(&B, Slot, FVector4(Halden::Way(At), Wide), FVector4(Halden::Way(Fall), 1)); };
	const hw::Json& Up = Layout["to_sun"]; In->Air.Open(this, Root, Shared, FVector(Up[0].n(), -Up[1].n(), Up[2].n()), Keep); In->Air.Light = [this](UPrimitiveComponent* On, const FVector& At) { In->Room(On, At); };

	In->Loose.Light = [this](UPrimitiveComponent* On, const FVector& At) { In->Room(On, At); }; In->Loose.Open(this, Root, G, ReadJson(TEXT("data/loose.json")), In->Home, &In->Long, &In->Pump, Keep); In->Host.Things = In->Loose.Things.get(); In->Host.Papers = In->Loose.Papers.get();
	In->Lights.Light = [this](UPrimitiveComponent* On, const FVector& At) { In->Room(On, At); }; In->Lights.Open(this, Root, Keep); In->Host.Lamps = &In->Lights; In->Host.Game = &G;

	Bomb.Add(Piece(TEXT("Bomb"), TEXT("/Game/Halden/Props/SM_ammo_box.SM_ammo_box"), true)); Bomb.Add(Piece(TEXT("BombTop"), TEXT("/Game/Halden/Extras/SM_BombTop.SM_BombTop"), true)); Bomb.Add(Piece(TEXT("BombLamp"), TEXT("/Game/Halden/Extras/SM_BombLamp.SM_BombLamp"), false)); for (UStaticMeshComponent* C : Bomb) C->SetVisibility(false);
	for (int32 i = 0; i < 2; i++) if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, i ? TEXT("/Game/Halden/Mat/MI_SiteB.MI_SiteB") : TEXT("/Game/Halden/Mat/MI_SiteA.MI_SiteA")))
	{
		UDecalComponent* D = NewObject<UDecalComponent>(this); D->SetupAttachment(Root); D->DecalSize = FVector(12, 115, 115); D->SetDecalMaterial(M); D->SetFadeScreenSize(0.f); D->SetWorldLocationAndRotation(Halden::Spot(hw::SITES[i].p), FRotator(-90.0, FMath::RadiansToDegrees(i ? 1.45 : -0.12), 0.0)); D->RegisterComponent(); AddInstanceComponent(D); D->SetVisibility(false); Marks.Add(D);
	}

	{
		hw::Bank Real, Made, Echo, Far, Load; Made.wide = Echo.wide = Far.wide = Load.wide = true; auto Read = [](hw::Bank& B, const TCHAR* Name) { TArray<uint8> F; const bool bOk = FFileHelper::LoadFileToArray(F, *DataFile(Name)) && B.load(std::vector<uint8_t>(F.GetData(), F.GetData() + F.Num())); if (!bOk) UE_LOG(LogHalden, Error, TEXT("Cannot read %s"), Name); return bOk; }; const double T0 = FPlatformTime::Seconds();
		if (Read(Real, TEXT("data/bank.bin")) && Read(Made, TEXT("data/made.bin")) && Read(Echo, TEXT("data/echo.bin")) && Read(Far, TEXT("data/rifle.bin")) && Read(Load, TEXT("data/shotgun.bin"))) In->Audio->open({ &Made, &Real, &Echo, &Far, &Load }); if (Read(In->Mouths.people, TEXT("data/voice.bin"))) { G.talk = &In->Mouths; TArray<uint8> F; if (!FFileHelper::LoadFileToArray(F, *DataFile(TEXT("data/voice_more.bin"))) || !In->Mouths.people.more(std::vector<uint8_t>(F.GetData(), F.GetData() + F.Num()))) UE_LOG(LogHalden, Error, TEXT("Cannot read data/voice_more.bin")); } In->Audio->luck.s = FPlatformTime::Cycles(); In->Audio->world = &G.world; In->Audio->shotNear = [this](const hw::V3& P) { In->Mouths.shot(P); };
		Speaker = NewObject<UHaldenSound>(this); Speaker->From = In->Audio; Speaker->SetupAttachment(Root); Speaker->RegisterComponent(); Speaker->Start(); UE_LOG(LogHalden, Display, TEXT("Sound: %d kinds, %d voices, unpacked in %.0f ms"), int32(Real.s.size() + Made.s.size() + Far.s.size()), int32(In->Mouths.people.v.size()), (FPlatformTime::Seconds() - T0) * 1000.0);
	}
	In->bReady = true; In->Desk.Load(); In->Desk.bGuns = In->Game.you->both; for (int32 i = 0; i < 5; i++) In->Desk.Unit += TEXT("0123456789ABCDEF")[FMath::RandRange(0, 15)]; if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->SetViewTarget(this); AddTickPrerequisiteActor(PC); }
	const TCHAR* Line = FCommandLine::Get(); const bool bTour = FParse::Param(Line, TEXT("HaldenTour")), bWatch = FParse::Param(Line, TEXT("HaldenWatch"));
	if (UGameViewportClient* V = GetWorld()->GetGameViewport(); V && !bTour) { SAssignNew(In->Sheet, SHaldenSheet); In->Sheet->Draw = [this](FHaldenPen& P) { if (!In || !In->bReady) return; if (const APlayerController* PC = GetWorld()->GetFirstPlayerController()) { float X = -1.f, Y = -1.f; if (In->Desk.Page != FHaldenDesk::Play && PC->GetMousePosition(X, Y)) { FVector2D S; GetWorld()->GetGameViewport()->GetViewportSize(S); In->Desk.Mouse = S.X > 1 ? FVector2f(X / float(S.X) * P.W, Y / float(S.Y) * P.H) : FVector2f(-1, -1); } } In->Desk.Paint(P, In->Game); In->Desk.Hot = P.Hot; }; V->AddViewportWidgetContent(In->Sheet.ToSharedRef(), 10); }
	if (GEngine) GEngine->Exec(GetWorld(), TEXT("DisableAllScreenMessages")); /* red engine warnings belong in the log, not across the picture */ Turn(FHaldenDesk::Title); Light(FParse::Param(Line, TEXT("HaldenBaked")) || (In->Desk.bBaked && !bTour)); if (bTour) StartTour(true); else if (bWatch) StartWatch(true);
	UE_LOG(LogHalden, Display, TEXT("Halden Works is running: %d doors, %d people in the file"), (int32)In->Doors->all.size(), (int32)In->Game.people.bodies.size());
}
void AHaldenDirector::EndPlay(const EEndPlayReason::Type Why) { FHaldenLens Off; Off.bOn = false; FHaldenLens::Set(Off); if (Speaker) Speaker->Stop(); if (In && In->Sheet) { In->Sheet->Draw = nullptr; if (UGameViewportClient* V = GetWorld()->GetGameViewport()) V->RemoveViewportWidgetContent(In->Sheet.ToSharedRef()); } In.Reset(); Super::EndPlay(Why); }

void AHaldenDirector::StandAt(double X, double Y, double FacingDeg, double PitchDeg)
{
	if (!In || !In->bReady) return; if (In->Desk.Page != FHaldenDesk::Play) { In->Waiting.clear(); Turn(FHaldenDesk::Play); } In->Player->reset(hw::V3(X, 0, -Y), FMath::DegreesToRadians(FacingDeg)); In->Player->pitch = In->Player->aimPitch = FMath::DegreesToRadians(PitchDeg); In->bCut = true;
}

/** Live light, or what was baked for the web game: the second one is for comparing, and for laptops that cannot keep up with the first. */
void AHaldenDirector::Light(bool bBaked)
{
	auto Set = [](const TCHAR* Name, int32 V) { if (IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(Name)) C->Set(V, ECVF_SetByGameOverride); };
	Set(TEXT("r.Shadow.Virtual.AllowScreenOverflowMessages"), 0); // a yellow line across the picture is not for the player
	if (!FParse::Param(FCommandLine::Get(), TEXT("HaldenEpic"))) { Set(TEXT("sg.GlobalIlluminationQuality"), 2); Set(TEXT("sg.ReflectionQuality"), 2); } // one step below the top: half as fast again, and next to no difference in the picture
	// The scans are four thousand pixels wide. With the gigabyte Unreal keeps for pictures by itself, the walls beside you are shown at half or a quarter of that.
	FTextureMemoryStats Room; RHIGetTextureMemoryStats(Room); const int32 Have = int32(FMath::Max(Room.TotalGraphicsMemory, int64(Room.DedicatedVideoMemory) * 3 / 4) >> 20); if (Have > 3500) Set(TEXT("r.Streaming.PoolSize"), FMath::Clamp(Have * 37 / 100, 1000, 3400)); Set(TEXT("r.MaxAnisotropy"), 16);
	if (In) In->bBaked = bBaked; Set(TEXT("r.DynamicGlobalIlluminationMethod"), bBaked ? 0 : 1); Set(TEXT("r.ReflectionMethod"), bBaked ? 2 : 1); if (Shared) UKismetMaterialLibrary::SetScalarParameterValue(this, Shared, TEXT("Baked"), bBaked ? 1.f : 0.f);
	for (TActorIterator<AActor> It(GetWorld()); It; ++It) { if (USkyLightComponent* S = It->FindComponentByClass<USkyLightComponent>()) { S->SetVisibility(!bBaked); if (!bBaked) S->RecaptureSky(); } if (It->ActorHasTag(TEXT("LampLight"))) It->SetActorHiddenInGame(bBaked); }
}

// ------------------------------------------------------------------ from one page to the next: menu, match, pause, result
void AHaldenDirector::Turn(int32 Page)
{
	FHaldenDesk& D = In->Desk; D.Page = FHaldenDesk::EPage(Page); D.Hot = 0; D.Mouse = FVector2f(-1, -1);
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { const bool bPlay = Page == FHaldenDesk::Play; PC->SetShowMouseCursor(!bPlay); if (bPlay) PC->SetInputMode(FInputModeGameOnly()); else { FInputModeGameAndUI M; M.SetHideCursorDuringCapture(false); M.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock); PC->SetInputMode(M); } PC->FlushPressedKeys(); }
	if (Page == FHaldenDesk::Title) { In->Mouths.clear(); In->Audio->still(); Scene(); }
}
/** Three of them waiting in the hall behind the menu. */
void AHaldenDirector::Scene()
{
	FInside& I = *In; hw::Rules& G = I.Game; G.match.reset(); G.crowd.clear(); G.clearTimers(); G.tidy(); G.hud = hw::Hud(); G.cutting.reset(); G.reboot(0); G.pipe.dazed = 0; I.Seen.clear(); I.Player->reset(hw::V3(-8, 0, 5), 0); I.Player->setTorch(false, true); I.Player->shell->hide(); I.Waiting.clear();
	struct FAt { int32 Kit; double X, Y, Yaw; }; for (const FAt& A : { FAt{ 0, 7.6, 9.6, 2.7 }, FAt{ 1, 9.6, 12.4, 2.2 }, FAt{ 3, 6.9, 13.6, 3.4 } }) { const hw::Rules::Kit& K = G.kits[0][size_t(A.Kit)]; auto B = std::make_unique<hw::Body>(G, K.model, hw::V3(A.X, 0, -A.Y), A.Yaw, K.helmet, K.goggles); B->team = "blue"; B->home = B->pos; B->wait = hw::rand(6, 30); I.Waiting.push_back(std::move(B)); }
}
void AHaldenDirector::Title(float Dt)
{
	hw::Rules& G = In->Game; G.time += Dt; for (auto& B : In->Waiting) B->update(Dt); In->Doors->update(Dt); const double T = G.time; G.cam.p = hw::V3(4.2 + std::sin(T * 0.23) * 0.05, 1.5 + std::sin(T * 1.4) * 0.006, -4.5 + std::sin(T * 0.17) * 0.05);
	hw::V3 D = hw::V3(15 + std::sin(T * 0.13) * 1.1, 1.75 + std::sin(T * 0.31) * 0.12, -21) - G.cam.p; D.norm(); G.cam.q = hw::Q4::axis(hw::V3(0, 1, 0), std::atan2(-D.x, -D.z)) * hw::Q4::axis(hw::V3(1, 0, 0), std::asin(D.y)); G.cam.up(); G.pipe.glitch = hw::damp(G.pipe.glitch, 0, 5, Dt); G.pipe.flash = hw::damp(G.pipe.flash, 0, 26, Dt); G.pipe.cover.z = 0;
}
void AHaldenDirector::Press(int32 Button)
{
	FInside& I = *In; FHaldenDesk& D = I.Desk; if (!Button) return;
	if (Button == FHaldenDesk::Go) { if (D.Page != FHaldenDesk::Pause) { I.Waiting.clear(); I.Seen.clear(); hw::Match::Setup S; S.bomb = D.bBomb; S.size = D.Size; S.target = D.Target; S.level = D.Level; S.turns = true; S.rifles = I.Game.you->both; I.Game.you->pick = S.rifles ? D.Arm : 0; S.alive = true; I.Game.open(S); I.bCut = true; } I.Game.hud.always = D.bAlways; I.Game.fx.on = D.bBlood; Turn(FHaldenDesk::Play); }
	else if (Button == FHaldenDesk::Leave) Turn(FHaldenDesk::Title); else if (Button == FHaldenDesk::Quit) UKismetSystemLibrary::QuitGame(this, GetWorld()->GetFirstPlayerController(), EQuitPreference::Quit, false); else { D.Press(Button); if (Button / 10 * 10 == FHaldenDesk::Lamps) Light(D.bBaked); }
}

void AHaldenDirector::Tick(float Dt)
{
	Super::Tick(Dt); if (!In || !In->bReady) return; FInside& I = *In; const float Step = I.Seq > 0 ? 1.f / 60.f : FMath::Min(Dt, 0.05f); hw::Input K; FHaldenDesk& D = I.Desk;
	APlayerController* PC = GetWorld()->GetFirstPlayerController(); if (PC && PC->GetViewTarget() != this) PC->SetViewTarget(this); const bool bAlone = I.Stop >= 0 || I.WatchAt >= 0; // nobody is asked for anything while it photographs itself
	if (PC && !bAlone)
	{
		auto Down = [&](const FKey& A, const FKey& B) { return PC->IsInputKeyDown(A) || PC->IsInputKeyDown(B); }; auto Tap = [&](const FKey& A) { return PC->WasInputKeyJustPressed(A); };
		if (D.Page != FHaldenDesk::Play) { if (Tap(EKeys::LeftMouseButton)) Press(D.Hot); else if (Tap(EKeys::Enter)) Press(FHaldenDesk::Go); else if (D.Page == FHaldenDesk::Pause && Tap(EKeys::Escape)) Turn(FHaldenDesk::Play); }
		else if (Tap(EKeys::Escape) || Tap(EKeys::P)) Turn(FHaldenDesk::Pause);
		else
		{
			float MX = 0.f, MY = 0.f; PC->GetInputMouseDelta(MX, MY); const double Fine = 0.0019 * D.Look;
			K.moveX = (Down(EKeys::D, EKeys::Right) ? 1 : 0) - (Down(EKeys::A, EKeys::Left) ? 1 : 0); K.moveY = (Down(EKeys::W, EKeys::Up) ? 1 : 0) - (Down(EKeys::S, EKeys::Down) ? 1 : 0); K.lean = (PC->IsInputKeyDown(EKeys::E) ? 1 : 0) - (PC->IsInputKeyDown(EKeys::Q) ? 1 : 0); K.sprint = Down(EKeys::LeftShift, EKeys::RightShift);
			if (FMath::Abs(MX) < 400.f && FMath::Abs(MY) < 400.f) { K.lookX = MX * Fine; K.lookY = -MY * Fine; } K.fire = PC->IsInputKeyDown(EKeys::LeftMouseButton) || Tap(EKeys::LeftMouseButton); K.aim = PC->IsInputKeyDown(EKeys::RightMouseButton); K.next = Tap(EKeys::LeftMouseButton);
			K.reload = Tap(EKeys::R); K.check_ = Tap(EKeys::G); K.torch = Tap(EKeys::F); K.crouch = Tap(EKeys::C); K.shout = Tap(EKeys::T) || Tap(EKeys::SpaceBar); K.use = Down(EKeys::T, EKeys::SpaceBar); K.board = PC->IsInputKeyDown(EKeys::Tab); K.arm = Tap(EKeys::One) ? 0 : Tap(EKeys::Two) ? 1 : Tap(EKeys::Three) ? 2 : -1; K.turn = Tap(EKeys::MouseScrollUp) ? 1 : Tap(EKeys::MouseScrollDown) ? -1 : 0; K.other = K.turn || Tap(EKeys::X);
		}
	}
	else if (I.Stop >= 0 && I.Stop < I.Stops.Num()) { const FInside::FStop& S = I.Stops[I.Stop]; K.aim = S.bAim; if (I.Seq == 1) { K.fire = S.Play == TEXT("fire"); K.reload = S.Play == TEXT("reload"); K.other = S.Play == TEXT("swap"); K.check_ = S.Play == TEXT("check"); } if (I.Lying) I.Over(K); }
	else if (I.WatchAt > 0 && D.Page == FHaldenDesk::Play) K = I.Drive();
	if (D.Page == FHaldenDesk::Pause || D.Page == FHaldenDesk::Report) Lens(0.f); // the last picture stays
	else { if (D.Page == FHaldenDesk::Title) Title(Step); else I.Game.step(Step, K); if (I.Host.Things) { const double T0 = FPlatformTime::Seconds(); I.Host.Things->update(Step); I.Loose.Worst = FMath::Max(I.Loose.Worst, (FPlatformTime::Seconds() - T0) * 1000.0); } I.Fx.update(Step); if (I.Host.Papers) I.Host.Papers->update(Step); if (D.Page != FHaldenDesk::Title) I.Beside(); if (D.Page != FHaldenDesk::Report) Show(Step); Faces(); Lens(Step); } Listen(Step);
	if (I.Stop >= 0) Tour(Dt); if (I.WatchAt >= 0) Watch(Dt);
}

/** What the microphone on the chest gets to hear. */
void AHaldenDirector::Listen(float Dt)
{
	FInside& I = *In; hw::Rules& G = I.Game; hw::Sound& A = *I.Audio; const bool bPlay = I.Desk.Page == FHaldenDesk::Play; A.desk.paused = I.Desk.Page == FHaldenDesk::Pause; if (I.Desk.Page == FHaldenDesk::Pause) return; A.volume = I.Desk.Loud; I.Mouths.title = !bPlay;
	I.Zone = G.world.zoneAt(G.cam.p, I.Zone); const hw::V3* Near = nullptr; double Best = 1e9; for (const hw::V3& L : I.Hum) if (const double D = L.dist2(G.cam.p); D < Best) { Best = D; Near = &L; }
	const hw::Player& P = *G.me; const double Over = !bPlay ? 0.0 : P.dead ? 0.85 * (G.match && G.match->watch ? G.match->lens.cover : P.shell ? P.shell->cam.cover : 0.0) : P.onCase ? 0.7 : P.wiping > 0 ? 0.8 : 0.0;
	I.Cover = hw::damp(I.Cover, Over, 16, Dt); A.update(Dt, G.cam, I.Zone->name, Near, I.Cover, bPlay && !P.dead ? P.armsBusy() : 0.0); I.Mouths.update(Dt);
}
void AHaldenDirector::Show(float Dt)
{
	FInside& I = *In; hw::Player& P = *I.Player; hw::Rules& G = I.Game; const bool bTitle = I.Desk.Page == FHaldenDesk::Title, bArms = P.showArms && !bTitle && !I.Close && !I.bMark; const FVector Eye = Halden::Spot(G.cam.p); Camera->SetWorldLocationAndRotation(Eye, Halden::View(G.cam.q));
	if (const UGameViewportClient* V = GetWorld()->GetGameViewport()) { FVector2D S; V->GetViewportSize(S); if (S.X > 1 && S.Y > 1) { const double A = S.X / S.Y, High = FMath::Lerp(80.0, double(LensHigh.GetValueOnGameThread()), double(Real)), Up = FMath::Min(FMath::DegreesToRadians(High), 2.0 * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(High + 38.0) / 2.0) / A)), Wide = 2.0 * FMath::Atan(FMath::Tan(Up / 2.0) * A); I.Desk.Up = float(FMath::Tan(Up / 2.0)); I.Desk.Aspect = float(A); Camera->SetFieldOfView(float(FMath::RadiansToDegrees(Wide))); } }

	Arms->SetVisibility(bArms); if (bArms) I.Arms.Pose(P.rig, Eye); for (int32 i = 0; i < Cuffs.Num(); i++) { Cuffs[i]->SetVisibility(bArms); if (bArms) { const FTransform At = Halden::Set(hw::cuff(P.rig, i / 2, i % 2)); Cuffs[i]->SetWorldLocationAndRotation(At.GetLocation(), At.GetRotation()); I.Room(Cuffs[i], Eye); } }
	const bool bLong = P.arm == hw::RIFLE, bPump = P.arm == hw::SHOTGUN; const hw::Pistol& W = P.gun; auto Put = [&](int32 i, const hw::M4& M, bool bSee) { bSee = bSee && bArms && !P.arm; Gun[i]->SetVisibility(bSee); if (bSee) Gun[i]->SetWorldTransform(Halden::Set(M)); }; const hw::V3 Across(0, 0, 1);
	Put(0, P.gunM * hw::M4::comp(I.Home[0], hw::Q4()), true); Put(1, P.gunM * hw::M4::comp(I.Home[1] + hw::V3(-W.back(), 0, 0), hw::Q4()), true); Put(2, P.gunM * hw::M4::comp(I.Home[2], hw::Q4::axis(Across, W.hammer())), true); Put(3, P.gunM * hw::M4::comp(I.Home[3], hw::Q4::axis(Across, W.trigger())), true);
	Put(4, P.gunM * hw::M4::comp(I.Home[4], hw::Q4()), W.mag); Put(5, P.gunM, W.round); Put(6, P.gunM, true); Put(7, P.heldM, P.held);
	for (int32 i = 0; i < Rifle.Num(); i++) { const bool bSpare = i == Halden::FRifle::PARTS; hw::M4 To; const bool bSee = (bSpare ? P.held : I.Long.At(i, P.rfl, To)) && bLong && bArms; Rifle[i]->SetVisibility(bSee); if (bSee) Rifle[i]->SetWorldTransform(Halden::Set(bSpare ? P.heldM : P.gunM * To)); }
	for (int32 i = 0; i < Shotgun.Num(); i++) { const bool bSpare = i == Halden::FShotgun::PARTS; hw::M4 To; const bool bSee = (bSpare ? P.held : I.Pump.At(i, P.sg, To)) && bPump && bArms; Shotgun[i]->SetVisibility(bSee); if (bSee) Shotgun[i]->SetWorldTransform(Halden::Set(bSpare ? P.heldM : P.gunM * To)); }

	if (bArms) { I.Room(Arms, Eye); for (UStaticMeshComponent* C : Gun) I.Room(C, Eye); if (bLong) for (UStaticMeshComponent* C : Rifle) I.Room(C, Eye); if (bPump) for (UStaticMeshComponent* C : Shotgun) I.Room(C, Eye); } I.Scope.Show(bArms && bLong, P.ads, P.gunM, G.cam, Camera->PostProcessSettings, I.bBaked, Dt); for (UMaterialInstanceDynamic* L : { Glass.Get(), RifleGlass.Get(), ShotgunGlass.Get() }) if (L) L->SetScalarParameterValue(TEXT("Glow"), P.torch.on ? 1250.f : 0.f);
	Torch->SetVisibility(P.torch.on); if (P.torch.on) Torch->SetWorldLocationAndRotation(Halden::Spot(P.torch.pos), FRotationMatrix::MakeFromX(Halden::Way(P.torch.dir)).ToQuat());
	for (int32 i = 0; i < Leaves.Num(); i++) { const hw::Leaf& L = *I.Doors->all[(size_t)i]; Leaves[i]->SetWorldLocationAndRotation(FVector(L.x, -L.y, 0) * 100.0, FRotator(0.0, -FMath::RadiansToDegrees(L.angle()), 0.0)); I.Room(Leaves[i], FVector(L.x, -L.y, 1.0) * 100.0); }

	TArray<FHaldenCrew::FWho> All; if (bTitle) for (auto& B : I.Waiting) All.Add({ B.get(), false }); else for (hw::Person* X : G.crowd) if (hw::Body* B = X->flesh(); B && !X->retired) All.Add({ B, X->team == "red" });
	I.Air.Show(I.Fx, I.Doors.get(), G.cam, P); I.Loose.Show(P.lostGun); I.Lights.Show(Dt, I.Fx, I.bBaked); I.Crew.Show(All, bTitle || I.Close ? nullptr : static_cast<hw::Fallen*>(P.shell.get()), Eye, P.stoop > 0.06);

	const hw::Match* M = bTitle ? nullptr : G.match.get(); const bool bBombs = M && M->o.bomb, bBox = bBombs && M->dev.seen; for (UDecalComponent* K : Marks) K->SetVisibility(bBombs);
	for (int32 i = 0; i < Bomb.Num(); i++) { Bomb[i]->SetVisibility(bBox && (i != 2 || M->lampOn())); if (bBox) { Bomb[i]->SetWorldTransform(FTransform(Halden::Turn(hw::Q4::axis(hw::V3(0, 1, 0), M->dev.yaw)), Halden::Spot(M->dev.p), FVector(1.15))); I.Room(Bomb[i], Halden::Spot(M->dev.p) + FVector(0, 0, 40)); } }
}

/** Every face is covered at all times, standing or down, like footage cleared for release. */
void AHaldenDirector::Faces()
{
	FInside& I = *In; hw::Rules& G = I.Game; hw::Pipe& P = G.pipe; const hw::World& W = G.world; std::vector<hw::Body*> All; const bool bTitle = I.Desk.Page == FHaldenDesk::Title; struct FOne { double D; hw::V3 At; }; std::vector<FOne> L; const hw::M4 Lens = G.cam.m.inv();
	if (bTitle) for (auto& B : I.Waiting) All.push_back(B.get()); else { for (hw::Person* X : G.crowd) if (hw::Body* B = X->flesh(); B && !X->retired) All.push_back(B); if (hw::Body* Me = I.Player->flesh(); Me && Me->down && G.match && G.match->watch) All.push_back(Me); }
	static const double Side[6][2] = { { 0, 0.13 }, { 0, -0.09 }, { 0.1, 0.02 }, { -0.1, 0.02 }, { 0.07, 0.1 }, { -0.07, 0.1 } };
	for (hw::Body* B : All)
	{
		const hw::V3 F = B->face(), C = G.cam.p; const double D = F.dist(C); if (D > 60) continue; bool bSee = W.clear(C, F) || W.clear(C, B->eye); const double Q = std::max(hw::hypot2(F.x - C.x, F.z - C.z), 1e-3), X = -(F.z - C.z) / Q, Z = (F.x - C.x) / Q;
		for (int32 i = 0; i < 6 && !bSee; i++) bSee = W.clear(C, hw::V3(F.x + X * Side[i][0], F.y + Side[i][1], F.z + Z * Side[i][0])); if (bSee) I.Seen[B] = G.time; else { const auto T = I.Seen.find(B); if (T == I.Seen.end() || G.time - T->second > 0.3 || T->second > G.time) continue; } // any part in view counts, and the blur lets go late
		const hw::V3 A = Lens * F; if (A.z > -0.1) continue; L.push_back({ D, A });
	}
	std::sort(L.begin(), L.end(), [](const FOne& A, const FOne& B) { return A.D < B.D; }); P.faceN = 0; const double Up = I.Desk.Up, Wide = Up * I.Desk.Aspect;
	for (const FOne& O : L) { if (P.faceN >= 11) break; const double Z = -O.At.z, X = O.At.x / Z / Wide, Y = O.At.y / Z / Up; if (FMath::Abs(X) > 1.3 || FMath::Abs(Y) > 1.3) continue; hw::Pipe::V4& T = P.faces[P.faceN++]; T.x = X * 0.5 + 0.5; T.y = Y * 0.5 + 0.5; T.z = 0.156 / Z * (1 + 0.13 / Z) / Up * 0.5 + 0.0018; T.w = FMath::Max(Z * 100.0 - 27.0, 1.0); } // w: nearer than this, cm, and it is something in front of the face
}

void AHaldenDirector::Lens(float Dt)
{
	FInside& I = *In; const hw::Pipe& P = I.Game.pipe; FHaldenLens L; L.bOn = bPicture; L.bGauge = bGauge; L.bCut = I.bCut; I.bCut = false; L.Time = float(I.Game.time); L.Dt = Dt; L.Dazed = float(P.dazed); L.Glitch = float(P.glitch); L.Flash = float(P.flash); L.Smudge = float(P.smudge);
	L.Cover = FVector3f(P.cover.x, P.cover.y, P.cover.z); L.Band = FVector3f(P.band0, P.band1, P.band ? 1 : 0); L.FaceN = FMath::Min(P.faceN, 11); auto Four = [](const hw::Pipe::V4& V) { return FVector4f(V.x, V.y, V.z, V.w); }; for (int32 i = 0; i < 12; i++) L.Drops[i] = Four(P.drops[i]); for (int32 i = 0; i < 11; i++) L.Faces[i] = Four(P.faces[i]);
	L.Real = Real; L.Fisheye = FMath::Lerp(0.42f, LensBend.GetValueOnGameThread(), Real); L.Rim = LensRim.GetValueOnGameThread(); L.Dark = LensDark.GetValueOnGameThread(); { const float Rate = Frames > 0.f ? Frames : I.Desk.bVideo ? 30.f : 0.f; L.Every = Rate > 0.f ? 1.f / Rate : 0.f; } const FVector Eye = Halden::Spot(I.Game.cam.p); double Beat = 0; for (const FInside::FLamp& Lamp : I.Lamps) Beat += (Lamp.bBright ? 0.05 : 0.02) / (1.0 + FVector::DistSquared(Lamp.At, Eye) / (300.0 * 300.0));
	I.Bright = hw::damp(I.Bright, FMath::Max(I.LightAt(Eye), I.Player->torch.on ? 0.02 : 0.0), 3.0, Dt); L.Mains = FVector3f(float(FMath::Min(Beat / (1.0 + 20.0 * I.Bright), 0.05)), float(FMath::Frac(0.13 * I.Game.time)), 2.4f);
	// A camera without an iris takes light by the length of the shutter: a thirtieth of a second in the dark corridor, a few hundredths of that by the windows.
	FPostProcessSettings& P2 = Camera->PostProcessSettings; P2.bOverride_LumenDiffuseColorBoost = P2.bOverride_LumenSkylightLeaking = true; P2.LumenDiffuseColorBoost = FMath::Clamp(Bounce.GetValueOnGameThread(), 1.f, 4.f); P2.LumenSkylightLeaking = FMath::Clamp(Leak.GetValueOnGameThread(), 0.f, 1.f); const double Open = FMath::Clamp(0.0075 / FMath::Max(I.Bright, 0.001), 0.10, 1.0); P2.MotionBlurTargetFPS = Real > 0.f ? 30 : 60; P2.MotionBlurAmount = Real > 0.f ? float(FMath::Lerp(1.0, Open, double(Real))) : 1.f; P2.MotionBlurMax = Real > 0.f ? 8.f : 5.f;
	if (Rifle.Num() && Rifle[Halden::FRifle::Eye]->IsVisible()) I.Scope.Seen(I.Player->gunM, I.Game.cam, I.Desk.Up, I.Desk.Aspect, L.Sight, L.SightIn);
	I.Game.pipe.band = false; static const bool bFits = HaldenLensBuilt() == HaldenLensShape();
	if (bFits) FHaldenLens::Set(L); else if (GEngine) GEngine->AddOnScreenDebugMessage(7311, 2.f, FColor::Yellow, TEXT("The last build stopped halfway, so the body camera is off. Close the game and run SETUP.bat."));
}

// ------------------------------------------------------------------ a walk through the building that photographs itself, to be laid beside the same places in the web game (Reference/)
void AHaldenDirector::StartTour(bool bQuitAfter)
{
	if (!In || !In->bReady) return; In->Game.match.reset(); In->Game.crowd.clear(); In->WatchAt = -1; const hw::Json J = ReadJson(TEXT("data/tour.json")); In->Stops.Reset();
	for (const hw::Json& S : J["stops"].list) In->Stops.Add({ FString(UTF8_TO_TCHAR(S["name"].str.c_str())), S["x"].n(), S["y"].n(), S["facing"].n(), S["pitch"].n(), S["torch"].n() > 0, S["aim"].n() > 0, S["baked"].n() > 0, int32(S["shoot"].n()), S["keep"].n() > 0, int32(S["bullets"].n()), S["shotgun"].n() > 0 ? int32(hw::SHOTGUN) : S["rifle"].n() > 0 ? int32(hw::RIFLE) : int32(hw::PISTOL), FString(UTF8_TO_TCHAR(S["play"].str.c_str())) });
	if (FString Only; FParse::Value(FCommandLine::Get(), TEXT("HaldenStops="), Only, false)) { TArray<FString> Want; Only.ParseIntoArray(Want, TEXT(",")); In->Stops.RemoveAll([&](const FInside::FStop& S) { return !Want.ContainsByPredicate([&](const FString& W) { return S.Name.StartsWith(W); }); }); } // -HaldenStops=30,31: only these
	In->Tries.Reset(); if (FParse::Param(FCommandLine::Get(), TEXT("HaldenTry"))) FFileHelper::LoadFileToStringArray(In->Tries, *(FPaths::ProjectSavedDir() / TEXT("try.txt"))); // one experiment a line, console commands split by ;
	In->Stop = -1; In->bQuit = bQuitAfter; In->Wait = 0; if (In->Stops.Num()) { In->Stop = 0; In->Wait = -1; }
}
void AHaldenDirector::FInside::Stage(bool bFriend, double X, double Y, double Facing)
{
	hw::Match::Setup O; O.size = 3; O.target = 3; O.bomb = false; O.alive = true; Game.open(O); for (int32 i = 0; i < 400 && Game.match->phase == hw::Match::PREP; i++) Game.step(1.0 / 60.0, hw::Input());
	Ours = Player->pos; for (hw::Person* Q : Game.crowd) if (Q->team == "red") if (hw::Body* B = Q->flesh()) Theirs = B->pos; /* each side waits where it started, out of the other's sight: they would shoot each other, and that ends the round */
	const double F = FMath::DegreesToRadians(Facing); Player->reset(hw::V3(X, 0, -Y), F); for (hw::Person* Q : Game.crowd) if (!Lying && (Q->team == "blue") == bFriend) Lying = Q->flesh(); if (!Lying) return; bAsked = false; const hw::V3 Ahead(-FMath::Sin(F), 0, -FMath::Cos(F)); Lying->pos = Player->pos + Ahead * 1.9; Lying->yaw = F; Game.step(1.0 / 60.0, hw::Input());
	hw::Mark H; H.yes = true; H.t = 1.5; H.i = 1; H.dmg = 200; hw::V3 D = Lying->mid - Player->eye; D.norm(); Lying->hit(H, Player->eye, D, Player); if (!Lying->rag) return; if (!Lying->wounded) { Lying->wounded = true; Lying->rag->fate("legs"); Lying->rag->hurt = true; } Lying->rag->linger = 90; Lying->rag->cap = 120;
}
/** Walks over to them, once the pictures of the place are taken, and does what the key does. The others wait far away. */
void AHaldenDirector::FInside::Over(hw::Input& K)
{
	for (hw::Person* Q : Game.crowd) if (hw::Body* B = Q->flesh(); B != Lying) { B->pos = Q->team == "blue" ? Ours : Theirs; B->health = 1e6; } if (Seq < 1 || !Lying->rag || bAsked) return;
	const hw::V3 C = Lying->rag->p[hw::CH]; const double DX = C.x - Player->pos.x, DZ = C.z - Player->pos.z, Far = hw::hypot2(DX, DZ); K.lookX = -hw::clamp(hw::angDiff(std::atan2(-DX, -DZ), Player->yaw), -0.08, 0.08); if (Far > 1.3) K.moveY = 1; else { K.shout = K.use = true; bAsked = true; }
}
void AHaldenDirector::Tour(float Dt)
{
	FInside& I = *In; if (I.Stop >= I.Stops.Num()) { I.Stop = -1; Light(false); UE_LOG(LogHalden, Display, TEXT("Tour done: Saved/HaldenTour")); if (I.bQuit) UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false); return; }
	const FInside::FStop& S = I.Stops[I.Stop]; if (I.Wait < 0) { I.Seq = -1; I.Player->pick = S.Arm; if (I.Lying) { I.Lying = nullptr; I.Game.match.reset(); I.Game.crowd.clear(); I.Game.clearTimers(); I.Seen.clear(); } StandAt(S.X, S.Y, S.Facing, S.Pitch); if (S.Play == TEXT("floor") || S.Play == TEXT("friend")) { I.Stage(S.Play == TEXT("friend"), S.X, S.Y, S.Facing); I.bCut = true; } I.Player->setTorch(S.bTorch, true); Light(S.bBaked); if (I.Loose.Things && !S.bKeep) { I.Loose.Things->reset(); for (int32 K = 0; K < S.Shoot; K++) { const double A = FMath::DegreesToRadians(S.Facing + 13.0 * (K % 3 - 1)), P = FMath::DegreesToRadians(S.Pitch + 11.0 * (K / 3 % 3 - 1)); I.Loose.Things->panes.cross(I.Player->pos + hw::V3(0, 1.5, 0), hw::V3(-FMath::Sin(A) * FMath::Cos(P), FMath::Sin(P), -FMath::Cos(A) * FMath::Cos(P)), 12.0); } }
		for (int32 K = 0; K < S.Bullets; K++) { const double A = FMath::DegreesToRadians(S.Facing + 9.0 * (K % 3 - 1) + 2.0 * (K / 3)), P = FMath::DegreesToRadians(S.Pitch + 8.0 * (1 - K / 3)); const hw::V3 D(-FMath::Sin(A) * FMath::Cos(P), FMath::Sin(P), -FMath::Cos(A) * FMath::Cos(P)); const hw::Hit H = I.Game.host.ray(I.Player->pos + hw::V3(0, 1.5, 0), D, 30.0); if (H.yes) { I.Fx.impact(H, D); if (!K) UE_LOG(LogHalden, Display, TEXT("%s: hit %s"), *S.Name, UTF8_TO_TCHAR(H.surface.c_str())); } }
		I.Wait = 0; I.Shots = 0; Real = 0.f; return; }
	if (FAssetCompilingManager::Get().GetNumRemainingAssets() > 0) { I.Wait = FMath::Min(I.Wait, 0.0); return; } // Unreal is still translating materials: grey stand-ins make no picture
	I.Wait += Dt; if (I.Wait > 1.0) { I.Took += Dt; I.Drawn++; } const double Settle = I.Stop == 0 ? 12.0 : 4.0; auto Shoot = [&](const TCHAR* End) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("HaldenTour") / (S.Name + End), false, false); };
	// From every place: with the camera of the web game, for comparing, the light itself as numbers, everything on, and with -HaldenGauge the light the web game had there.
	static const bool bWeb = FParse::Param(FCommandLine::Get(), TEXT("HaldenGauge")); const double T = I.Wait - Settle; auto Now = [&](int32 Step, double At) { if (I.Shots != Step || T < At) return false; I.Shots++; return true; };
	if (Now(0, 0.0)) { Shoot(TEXT(".png")); { const IRenderAssetStreamingManager& T = IStreamingManager::Get().GetRenderAssetStreamingManager(); UE_LOG(LogHalden, Display, TEXT("%s: surfaces want %lld MB, room for %lld MB, too much by %lld MB"), *S.Name, (long long)(T.GetRequiredPoolSize() >> 20), (long long)(T.GetPoolSize() >> 20), (long long)(T.GetMemoryOverBudget() >> 20)); } UE_LOG(LogHalden, Display, TEXT("%s: %.1f frames a second; game %.1f ms, drawing orders %.1f and %.1f ms, graphics card %.1f ms"), *S.Name, I.Drawn / FMath::Max(I.Took, 0.001), FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(GRHIThreadTime), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0))); I.Took = 0; I.Drawn = 0; }
	if (Now(1, 0.3)) bGauge = true; if (Now(2, 0.5)) Shoot(TEXT("_light.png")); if (Now(3, 0.8)) { bGauge = false; Real = 1.f; } if (Now(4, 2.8)) Shoot(TEXT("_real.png"));
	if (I.Seq > 0) // a movement, a sixtieth of a second from one picture to the next whatever the computer needs for them, and every few of them kept
	{
		const bool bLoad = S.Play == TEXT("reload"); const int32 Every = bLoad ? 20 : I.Lying ? 12 : S.Play == TEXT("fire") ? 4 : 8, All = bLoad ? 300 : I.Lying ? 320 : S.Play == TEXT("fire") ? 100 : 110; if (I.Seq % Every == 1) Shoot(*FString::Printf(TEXT("_s%03d.png"), I.Seq)); if (++I.Seq > All) I.Seq = -2; I.Wait -= Dt; return;
	}
	if (I.Shots == 5 && I.Seq == -1 && !S.Play.IsEmpty() && !I.Tries.Num() && T > 3.1) { if (S.Play == TEXT("reload")) I.Player->ammo = 1; I.Seq = 1; I.Shots = 105; return; } if (I.Shots == 105) { I.Shots = 5; I.Wait = Settle + 3.2; }
	if (Now(5, 3.2)) { if (bWeb) { Light(true); bGauge = true; } else I.Shots = 8; } if (Now(6, 4.2)) Shoot(TEXT("_web.png")); if (Now(7, 4.6)) bGauge = false;
	if (I.Shots == 8) { if (I.Try >= I.Tries.Num()) { I.Try = 0; I.Stop++; I.Wait = -1; return; } Light(false); TArray<FString> Do; I.Tries[I.Try].ParseIntoArray(Do, TEXT(";")); for (const FString& C : Do) if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) PC->ConsoleCommand(C.TrimStartAndEnd(), true); Real = 1.f; I.Shots = 9; I.Wait = Settle; I.Took = 0; I.Drawn = 0; return; }
	if (I.Shots == 9 && T < 0.9) { I.Took = 0; I.Drawn = 0; } // the last picture is still being written
	if (Now(9, 2.6)) { UE_LOG(LogHalden, Display, TEXT("%s: %.1f frames a second (drawing orders %.1f ms, graphics card %.1f ms) with %s"), *S.Name, I.Drawn / FMath::Max(I.Took, 0.001), FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0)), *I.Tries[I.Try]); Shoot(*FString::Printf(TEXT("_t%d.png"), I.Try)); } if (Now(10, 2.9)) bGauge = true; if (Now(11, 3.1)) Shoot(*FString::Printf(TEXT("_t%d_light.png"), I.Try)); if (Now(12, 3.4)) { bGauge = false; I.Try++; I.Shots = 8; }
}

// ------------------------------------------------------------------ a match that plays itself, for looking at the soldiers: you stand where you start and see it through, first your own camera, then theirs
void AHaldenDirector::StartWatch(bool bQuitAfter) { if (!In || !In->bReady) return; In->Stop = -1; Turn(FHaldenDesk::Title); In->WatchAt = 0; In->WatchT = -9.0; In->bFollow = FParse::Param(FCommandLine::Get(), TEXT("HaldenFollow")); In->bProof = FParse::Param(FCommandLine::Get(), TEXT("HaldenProof")); In->Proof0 = -1; In->bQuit = bQuitAfter; In->bStart = false; In->Close = nullptr; In->bMark = false; In->Flashes = 0; In->ShotAt = -1; In->Round = -1; In->Rest = In->Held = 0; In->Driver = FInside::FDriver(); In->Took = 0; In->Drawn = 0; In->Crew.bMeasure = true; In->Audio->desk.mute = true; In->Audio->desk.tape.reserve(48000 * 2 * 130); In->Audio->desk.taping = true; }
/** Somebody at the controls while nobody is: walks from place to place, aims at who comes into view, fires, reloads. Only here; the others in the match think for themselves as always. */
/** -HaldenProof (with -HaldenWatch): as soon as the first round is on, down behind something low with a long view over it, up to aim with the gun on it, one shot, and down again. Then a few quick rounds of one against one, to see both sides change ends. */
bool AHaldenDirector::FInside::Prove(hw::Input& K)
{
	hw::Match& M = *Game.match; hw::Player& P = *Player; if (P.dead || M.phase == hw::Match::PREP || M.round > 1) return false; const hw::World& W = Game.world;
	if (Proof0 < 0) {
		double Best = 0; for (const hw::Box* B : W.boxes) { if (B->z0 > 0.3 || B->z1 < 0.82 || B->z1 > 1.0 || std::max(B->hx, B->hy) < 0.5) continue;
			for (int32 S = 0; S < 4; S++) { const double Lx = S == 0 ? 1 : S == 1 ? -1 : 0, Ly = S == 2 ? 1 : S == 3 ? -1 : 0, X = Lx * (B->hx + 0.42), Y = Ly * (B->hy + 0.42), Wx = B->x + X * B->c - Y * B->s, Wy = B->y + X * B->s + Y * B->c; const hw::V3 At(Wx, 0, -Wy); hw::V3 D(B->x - Wx, 0, -B->y + Wy); D.norm(); hw::V3 Q = At; if (!W.zoneAt(At)) continue; W.resolve(Q, 0.27, 0.1, 1.6); if (Q.dist(At) > 0.05) continue; double Far = 0; while (Far < 16 && W.clear(At + hw::V3(0, 1.18, 0), At + hw::V3(0, 1.18, 0) + D * (Far + 1))) Far += 1; if (Far > Best) { Best = Far; ProofAt = At; ProofYaw = std::atan2(-D.x, -D.z); } } }
		Proof0 = Game.time; if (Best < 3) { UE_LOG(LogHalden, Display, TEXT("Proof: nothing low to shoot over")); return false; } P.pos = ProofAt; P.vel = hw::V3(); P.yaw = P.aimYaw = ProofYaw; P.aimPitch = 0; K.crouch = !P.wantCrouch; UE_LOG(LogHalden, Display, TEXT("Proof: behind cover at %.1f %.1f, %.0f metres of view"), ProofAt.x, ProofAt.z, Best); return true;
	}
	const double T = Game.time - Proof0; if (T > 11) return false; P.health = 100; K.aim = T > 2.5 && T < 8; K.fire = T > 6.5 && T < 6.6; K.lookX = -hw::clamp(hw::angDiff(ProofYaw, P.aimYaw) * 0.09, -0.06, 0.06); K.crouch = T > 10.5 && P.wantCrouch; return true;
}
hw::Input AHaldenDirector::FInside::Drive()
{
	hw::Input K; if (!Game.match) return K; if (bProof && Prove(K)) return K; hw::Match& M = *Game.match; hw::Player& P = *Player; FDriver& D = Driver; const int32 N = ++D.N; if (P.dead) { K.next = N % 260 == 0; return K; } if (M.phase == hw::Match::PREP) return K;
	static const hw::V3 STOPS[6] = { { 20.6, 0, -21.2 }, { 3.6, 0, -37.2 }, { -1.5, 0, -20 }, { 12, 0, -12 }, { 18, 0, -38 }, { 0.4, 0, 2 } }; hw::Person* E = nullptr; for (hw::Person* X : M.up[1]) if (X->pos.dist(P.pos) < 26 && Game.world.clear(P.eye, X->eye)) { E = X; break; }
	if (D.Way.empty() || D.At >= D.Way.size() || N % 240 == 0) { if (!D.Way.empty() && D.At >= D.Way.size()) D.K++; D.Way = Game.world.path(P.pos, STOPS[(D.K + size_t(M.round)) % 6]); if (D.Way.empty()) D.Way = { P.pos }; D.At = 0; } while (D.At < D.Way.size() && hw::hypot2(D.Way[D.At].x - P.pos.x, D.Way[D.At].z - P.pos.z) < 0.45) D.At++;
	const hw::V3 Q = E ? E->pos : D.Way[std::min(D.At, D.Way.size() - 1)]; const double Want = std::atan2(-(Q.x - P.pos.x), -(Q.z - P.pos.z)), Off = hw::angDiff(Want, P.yaw); K.lookX = -hw::clamp(hw::angDiff(Want, P.aimYaw) * 0.09, -0.06, 0.06); K.lookY = hw::clamp(P.aimPitch * 0.1 + 0.002, -0.05, 0.05);
	K.aim = !!E; K.fire = E && std::abs(hw::angDiff(Want, P.aimYaw)) < 0.05 && N % 22 < 4; K.reload = !E && P.ammo < (P.arm ? 3 : 5) && N % 90 == 0; K.arm = N % 60 == 5 ? M.round % hw::ARMS : -1; // another gun every round
	 K.sprint = !E && N % 900 < 300; if (!E) { K.moveX = -std::sin(Off); K.moveY = std::cos(Off); } else K.moveX = (N / 80) % 2 ? 0.6 : -0.6; return K;
}
/** The other camera: at arm's length and a bit, in front of one of them, wherever there is room for it. */
void AHaldenDirector::FInside::Beside()
{
	if (bMark) { hw::Cam& C = Game.cam; const hw::V3 Up = std::fabs(MarkOut.y) > 0.7 ? hw::V3(0.6, 0, 0.45) : hw::V3(0, 0.12, 0); C.p = MarkAt + MarkOut * (std::fabs(MarkOut.y) > 0.7 ? 1.05 : 0.45) + Up; hw::V3 D = MarkAt - C.p; D.norm(); C.q = hw::Q4::axis(hw::V3(0, 1, 0), std::atan2(-D.x, -D.z)) * hw::Q4::axis(hw::V3(1, 0, 0), std::asin(D.y)); C.up(); return; }
	if (!Close) return; hw::Body* B = nullptr; for (hw::Person* X : Game.crowd) if (X == Close && !X->retired) B = X->flesh(); if (!B) { Close = nullptr; bCut = true; return; }
	const bool bHands = !bFollow && WatchAt % 4 == 2 && B->rig.hand[1]; const hw::V3 At = bHands ? B->rig.hand[1]->at() : B->mid + hw::V3(0, 0.12, 0); hw::Cam& C = Game.cam; bool bRoom = false; const hw::Zone* Here = Game.world.zoneAt(B->pos); for (double Far : { bFollow ? 2.5 : bHands ? 0.95 : 1.9, bFollow ? 1.9 : bHands ? 0.8 : 1.3 }) for (double A : { Side, Side + 0.7, Side - 0.7, Side + 1.5, Side - 1.5, Side + 2.4, Side - 2.4, Side + 3.1 }) { if (bRoom) break; const double Y = B->yaw + A; const hw::V3 Out(std::sin(Y), 0, std::cos(Y)); C.p = At + Out * Far + hw::V3(0, 0.18, 0); const hw::V3 Behind = At + Out * (Far + 0.3) + hw::V3(0, 0.2, 0); bRoom = Game.world.zoneAt(Behind) == Here && Game.world.clear(At, Behind) && Game.world.clear(C.p, At); } if (!bRoom) { Close = nullptr; bCut = true; return; }
	hw::V3 D = At - C.p; D.norm(); C.q = hw::Q4::axis(hw::V3(0, 1, 0), std::atan2(-D.x, -D.z)) * hw::Q4::axis(hw::V3(1, 0, 0), std::asin(D.y)); C.up();
}
void AHaldenDirector::Watch(float Dt)
{
	FInside& I = *In; if (I.bStart) { I.bStart = false; FHaldenDesk& D = I.Desk; const FHaldenDesk Was = D; D.Size = I.bProof ? 1 : 5; D.Target = I.bProof ? 3 : 2; D.bBomb = false; Press(FHaldenDesk::Go); D.Size = Was.Size; D.Target = Was.Target; D.bBomb = Was.bBomb; I.Player->setTorch(true, true); } // one frame after the picture of the menu
	if (FAssetCompilingManager::Get().GetNumRemainingAssets() > 0) return;
	auto Shoot = [&](const TCHAR* Part) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("HaldenWatch") / FString::Printf(TEXT("shot%d_%s.png"), I.Flashes, Part), true, false); }; // a shot from close by: the flash itself, right after it, and what hangs in the air
	if (I.ShotAt >= 0) { I.ShotAt++; if (I.ShotAt == 2) Shoot(TEXT("b")); else if (I.ShotAt == 14) { Shoot(TEXT("c")); I.ShotAt = -1; I.Flashes++; } } else if (I.Flashes < 5 && I.WatchAt > 1 && I.WatchT > -1.2 && I.WatchT < -0.7 && !I.Player->dead && !I.bMark && I.Fx.lampK > 0 && (I.Fx.lamp - I.Game.cam.p).len() < (I.Close ? 5.0 : 2.2)) { I.ShotAt = 0; Shoot(I.Close ? TEXT("a_beside") : TEXT("a")); }
	if (const hw::Match* M = I.Game.match.get(); M && I.Player) { I.Rest = std::max(I.Rest, I.Player->prop); I.Held = std::max(I.Held, I.Player->hush); if (M->round != I.Round && !M->up[1].empty()) { I.Round = M->round; UE_LOG(LogHalden, Display, TEXT("Round %d: you start at %.0f %.0f, they start at %.0f %.0f"), I.Round, I.Player->pos.x, I.Player->pos.z, M->up[1][0]->pos.x, M->up[1][0]->pos.z); } }
	I.WatchT += Dt; if (I.WatchT > -1.3) { I.Took += Dt; I.Drawn++; } if (I.WatchT < 0) return; // the first half second after a picture is the picture being written, not the game
	I.WatchT = I.WatchAt == 0 ? -5.0 : -1.8;
	const TCHAR* What = I.Desk.Page == FHaldenDesk::Title ? TEXT("title") : I.bMark ? TEXT("mark") : I.Close ? TEXT("beside") : I.Player->dead ? TEXT("theirs") : TEXT("own"); UE_LOG(LogHalden, Display, TEXT("Watch %02d, %s: %.1f frames a second, %d people; graphics card %.1f ms; gun rested %.2f, breath held %.2f, lens at %.2f m"), I.WatchAt, What, I.Drawn / FMath::Max(I.Took, 0.001), int32(I.Game.crowd.size()), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0)), I.Rest, I.Held, I.Player->eye.y); I.Rest = I.Held = 0; I.Took = 0; I.Drawn = 0;
	FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("HaldenWatch") / FString::Printf(TEXT("%02d_%s.png"), I.WatchAt, What), true, false); if (I.WatchAt == 0) I.bStart = true;
	/* -HaldenFollow: strips of six pictures, a sixth of a second apart, of somebody on their way, whole body */
	if (I.bFollow && I.WatchAt > 0) { const int32 K = (I.WatchAt - 1) % 6; I.WatchT = K == 5 ? -1.1 : -0.16; if (K == 5 || !I.Close) { const hw::Person* Was = I.Close; I.Close = nullptr; double Most = -1; for (hw::Person* X : I.Game.crowd) if (!X->retired && !X->dead && X != I.Player && X->flesh()) { const double F = X->facing(), Side = std::abs(X->vel.x * std::cos(F) - X->vel.z * std::sin(F)), Way = X->speed + Side * 1.5 - (X == Was ? 1.5 : 0) + (I.WatchAt / 6 % 2 ? Side : 0); if (Way > Most) { Most = Way; I.Close = X; } } I.Side = (I.WatchAt / 6) % 3 * 0.8 + 0.5; I.bCut = true; } if (++I.WatchAt <= 84 && I.Desk.Page != FHaldenDesk::Report) return; I.WatchAt = 44; }
	const bool bWas = I.Close || I.bMark; I.Close = nullptr; I.bMark = false;
	if (!bWas && I.WatchAt % 6 == 1) { double Most = 0; for (const hw::Air::Stain& X : I.Fx.stains) if (X.on && X.w * X.h > Most) { Most = X.w * X.h; I.MarkAt = X.p; I.MarkOut = X.z; I.bMark = true; } if (I.bMark) UE_LOG(LogHalden, Display, TEXT("Watch: the largest stain is %.2f m2, %d made so far"), Most, I.Fx.stainsN); }
	if (!bWas && I.WatchAt % 6 == 5 && I.Host.Things) { const hw::Loose& L = *I.Host.Things; auto See = [&](const hw::V3& At, const hw::V3& Out) { I.MarkAt = At; I.MarkOut = Out; I.bMark = true; }; if (I.WatchAt % 12 == 5) for (const hw::Panes::Pane& P : L.panes.list) if (P.gone || P.holes) { const hw::V3 At = (P.lo + P.hi) * 0.5; See(At, (P.alongX ? hw::V3(At.x > 11 ? -1 : 1, 0, 0) : hw::V3(0, 0, At.z > -20 ? -1 : 1)) * 2.4); break; } if (!I.bMark) for (size_t i = L.all.size(); i-- > 0;) if (const hw::Thing& X = *L.all[i]; X.dropped ? X.name == "gun" || X.name == "rifle" || X.name == "shotgun" : X.moved) { See(X.p, hw::V3(0, 1, 0)); break; } } // a dropped pistol, a kicked chair, a broken window
	if (!bWas && !I.bMark && (I.WatchAt % 6 == 3 || I.WatchAt % 6 == 1) && I.Fx.holesN > 0) { const hw::Air::Hole& X = I.Fx.holes[(I.Fx.holesN - 1) % hw::Air::HOLES]; if (X.on) { I.MarkAt = X.p; I.MarkOut = X.q * hw::V3(0, 0, 1); I.bMark = true; } }
	if (!bWas && !I.bMark && I.WatchAt > 0 && I.Game.match) { std::vector<hw::Person*> L; for (hw::Person* X : I.Game.crowd) if (!X->retired && X->flesh() && X != I.Player) L.push_back(X); if (!L.empty()) { I.Close = L[size_t(I.WatchAt * 7 / 2) % L.size()]; if (I.WatchAt % 4 == 0) for (hw::Person* X : L) if (X->torchOn() || X->flesh()->wounded || X->flesh()->slung || X->flesh()->arm == hw::SHOTGUN) I.Close = X; // rather somebody with something new to look at
 I.Side = (I.WatchAt / 2) % 3 * 1.1 - 0.5; } } I.bCut = true; if (I.bProof) { I.Close = nullptr; I.bMark = false; if (I.Proof0 >= 0 && I.Game.time - I.Proof0 < 11) I.WatchT = -0.7; }
	if (++I.WatchAt > (I.bProof ? 90 : 44) || (I.bProof && I.Round >= 4) || I.Desk.Page == FHaldenDesk::Report) { I.WatchAt = -1; I.Close = nullptr; I.bMark = false; I.Crew.Tell(); I.Loose.Tell(); I.Air.Check(this); { hw::Desk& T = I.Audio->desk; T.taping = false; FPlatformProcess::Sleep(0.1f); TArray<float> X; X.Append(T.tape.data(), int32(T.tape.size())); T.tape.clear(); T.mute = false; UHaldenSound::Save(FPaths::ProjectSavedDir() / TEXT("HaldenWatch/sound.wav"), X, 48000); UE_LOG(LogHalden, Display, TEXT("Sound: %.0f s kept, never found: %s"), X.Num() / 96000.0, UTF8_TO_TCHAR(I.Audio->missing.c_str())); } UE_LOG(LogHalden, Display, TEXT("Watch done: Saved/HaldenWatch")); if (I.bQuit) UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false); }
}
