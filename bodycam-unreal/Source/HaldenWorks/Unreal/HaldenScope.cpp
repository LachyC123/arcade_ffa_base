#include "HaldenScope.h"
#include "HaldenRifle.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Scene.h"
#include "Engine/TextureRenderTarget2D.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"

static constexpr double HALF = 0.060;  // half of what the picture takes in, as a tangent; Scope.ush counts on the same number
static constexpr double SIGHTED = 25.0; // metres at which the pointed post and the bullet meet
static TAutoConsoleVariable<int32> ScopeSize(TEXT("Halden.ScopeSize"), 640, TEXT("Width and height of the picture in the telescope, before a match starts"));
static TAutoConsoleVariable<float> ScopeRest(TEXT("Halden.ScopeRest"), 0.2f, TEXT("Seconds between two pictures through the telescope while nobody looks into it, so that its light is worked out when somebody does"));

void FHaldenScope::Open(AActor* Owner, USceneComponent* Under, UStaticMeshComponent* Eye, const TArray<UPrimitiveComponent*>& Hide, TArray<TObjectPtr<UObject>>& Keep)
{
	if (!Eye || !Eye->GetStaticMesh()) return; const int32 N = FMath::Clamp(ScopeSize.GetValueOnGameThread(), 128, 2048);
	UTextureRenderTarget2D* T = NewObject<UTextureRenderTarget2D>(Owner); T->RenderTargetFormat = RTF_RGBA16f; T->ClearColor = FLinearColor::Black; T->bAutoGenerateMips = false; T->AddressX = TA_Clamp; T->AddressY = TA_Clamp; T->InitAutoFormat(uint32(N), uint32(N)); T->UpdateResourceImmediate(true); Keep.Add(T);
	USceneCaptureComponent2D* C = NewObject<USceneCaptureComponent2D>(Owner, TEXT("Telescope")); C->SetupAttachment(Under); C->TextureTarget = T; C->CaptureSource = SCS_FinalColorHDR; C->bCaptureEveryFrame = false; C->bCaptureOnMovement = false; C->bAlwaysPersistRenderingState = true; C->bUseRayTracingIfEnabled = true;
	C->FOVAngle = float(FMath::RadiansToDegrees(2.0 * FMath::Atan(HALF))); C->bOverride_CustomNearClippingPlane = true; C->CustomNearClippingPlane = 3.f;
	C->ShowFlags.SetAntiAliasing(true); C->ShowFlags.SetTemporalAA(true); C->ShowFlags.SetMotionBlur(false); C->ShowFlags.SetBloom(false); C->ShowFlags.SetEyeAdaptation(true); for (UPrimitiveComponent* H : Hide) if (H) C->HiddenComponents.Add(H);
	C->RegisterComponent(); Owner->AddInstanceComponent(C); Camera = C; Glass = Eye->CreateDynamicMaterialInstance(0); if (Glass) { Glass->SetTextureParameterValue(TEXT("View"), T); Glass->SetScalarParameterValue(TEXT("On"), 0.f); Keep.Add(Glass); }
}

void FHaldenScope::Show(bool bHeld, double Up, const hw::M4& Gun, const hw::Cam& Cam, const FPostProcessSettings& Like, bool bBaked, float Dt)
{
	if (!Camera || !Glass) return; const double On = bHeld ? hw::smooth(hw::clamp((Up - 0.10) / 0.25, 0, 1)) : 0.0; Glass->SetScalarParameterValue(TEXT("On"), float(On)); Since += Dt; if (!bHeld) return;
	const hw::V3 E = (Gun.inv() * Cam.p - hw::rifle::EYE) * 100.0; Glass->SetVectorParameterValue(TEXT("Eye"), FLinearColor(float(E.x), float(E.z), float(E.y)));
	if (Up < 0.06 && Since < ScopeRest.GetValueOnGameThread()) return; Since = 0.f; Pictures++;
	if (!bSet)
	{
		// The same light as the main camera works out, on a scene of its own: Unreal does not let a second camera have the first one's. No adjusting of any kind; the body camera does that to the whole picture afterwards.
		bSet = true; FPostProcessSettings& P = Camera->PostProcessSettings; P = Like; P.bOverride_DynamicGlobalIlluminationMethod = P.bOverride_ReflectionMethod = true;
		P.AutoExposureBias = 0.263f; // Unreal's idea of an exposure of nothing is a factor of 1.2
		P.bOverride_LumenFinalGatherQuality = true; P.LumenFinalGatherQuality = 1.f; P.bOverride_LumenReflectionQuality = true; P.LumenReflectionQuality = 0.5f; P.bOverride_MotionBlurAmount = true; P.MotionBlurAmount = 0.f; P.bOverride_LocalExposureHighlightContrastScale = P.bOverride_LocalExposureShadowContrastScale = true; P.LocalExposureHighlightContrastScale = P.LocalExposureShadowContrastScale = 1.f;
	}
	FPostProcessSettings& P = Camera->PostProcessSettings; P.DynamicGlobalIlluminationMethod = bBaked ? EDynamicGlobalIlluminationMethod::None : EDynamicGlobalIlluminationMethod::Lumen; P.ReflectionMethod = bBaked ? EReflectionMethod::None : EReflectionMethod::Lumen; P.bOverride_LumenDiffuseColorBoost = Like.bOverride_LumenDiffuseColorBoost; P.LumenDiffuseColorBoost = Like.LumenDiffuseColorBoost; P.bOverride_LumenSkylightLeaking = Like.bOverride_LumenSkylightLeaking; P.LumenSkylightLeaking = Like.LumenSkylightLeaking;
	const double Down = std::atan((hw::rifle::FRONT.y - hw::rifle::AXIS.y) / SIGHTED); const hw::Q4 Q = hw::Q4::rot(Gun); Camera->SetWorldLocationAndRotation(Halden::Spot(Gun * hw::rifle::FRONT), FRotationMatrix::MakeFromXZ(Halden::Way(Q * hw::V3(std::cos(Down), -std::sin(Down), 0)), Halden::Way(Q * hw::V3(0, 1, 0))).ToQuat()); Camera->CaptureSceneDeferred();
}
