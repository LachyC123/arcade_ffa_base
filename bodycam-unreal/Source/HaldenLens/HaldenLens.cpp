#include "HaldenLens.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Misc/CoreDelegates.h"
#include "Misc/EngineVersionComparison.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "GlobalShader.h"
#include "PixelShaderUtils.h"
#include "PostProcess/PostProcessMaterialInputs.h"
#include "RenderGraphUtils.h"
#include "SceneRenderTargetParameters.h"
#include "SceneTexturesConfig.h"
#include "SceneView.h"
#include "SceneViewExtension.h"
#include "ScreenPass.h"
#include "ShaderCore.h"
#include "ShaderParameterStruct.h"
#include "SystemTextures.h"

class FHaldenLensModule : public IModuleInterface
{
	virtual void StartupModule() override { AddShaderSourceDirectoryMapping(TEXT("/Halden"), FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("Shaders")))); }
};
IMPLEMENT_MODULE(FHaldenLensModule, HaldenLens)

// One set of inputs for every step; a step uses the ones it needs.
BEGIN_SHADER_PARAMETER_STRUCT(FHaldenPass, )
	SHADER_PARAMETER_STRUCT_REF(FViewUniformShaderParameters, View)
	SHADER_PARAMETER(FVector4f, OutSize) SHADER_PARAMETER(FVector4f, FullSize) SHADER_PARAMETER(FVector4f, SceneRect) SHADER_PARAMETER(FVector4f, ShowRect)
	SHADER_PARAMETER_SAMPLER(SamplerState, Smooth) SHADER_PARAMETER_SAMPLER(SamplerState, Exact) SHADER_PARAMETER_SAMPLER(SamplerState, DepthSampler)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Scene) SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Depth) SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Src) SHADER_PARAMETER_RDG_TEXTURE(Texture2D, LastExposure)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Bloom) SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Local) SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Exposure) SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Prev)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Last) SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Move) SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Kept)
	SHADER_PARAMETER(float, Real) SHADER_PARAMETER(FVector3f, Mains) SHADER_PARAMETER(float, Span)
	SHADER_PARAMETER(float, Roll) SHADER_PARAMETER(FVector2f, SrcTexel) SHADER_PARAMETER(float, First) SHADER_PARAMETER(float, Dt) SHADER_PARAMETER(float, Fresh)
	SHADER_PARAMETER(float, Fisheye) SHADER_PARAMETER(float, Rim) SHADER_PARAMETER(float, Dark) SHADER_PARAMETER(float, Time) SHADER_PARAMETER(float, Dazed) SHADER_PARAMETER(float, Glitch) SHADER_PARAMETER(float, Flash) SHADER_PARAMETER(float, Smudge)
	SHADER_PARAMETER(float, Levels) SHADER_PARAMETER(float, Around) SHADER_PARAMETER(float, WetLens) SHADER_PARAMETER(FVector3f, Cover) SHADER_PARAMETER(FVector4f, Sight) SHADER_PARAMETER(FVector4f, SightIn) SHADER_PARAMETER(FVector3f, Band) SHADER_PARAMETER(int32, FaceN)
	SHADER_PARAMETER_ARRAY(FVector4f, Drops, [12]) SHADER_PARAMETER_ARRAY(FVector4f, Faces, [11])
	SHADER_PARAMETER(FVector2f, Dir) SHADER_PARAMETER(float, Stage) SHADER_PARAMETER(float, Key) SHADER_PARAMETER(float, Rounding)
	RENDER_TARGET_BINDING_SLOTS()
END_SHADER_PARAMETER_STRUCT()

#define HALDEN_STEP(Name) \
	class FHalden##Name##PS : public FGlobalShader { public: DECLARE_GLOBAL_SHADER(FHalden##Name##PS); SHADER_USE_PARAMETER_STRUCT(FHalden##Name##PS, FGlobalShader); using FParameters = FHaldenPass; \
		static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& P) { return IsFeatureLevelSupported(P.Platform, ERHIFeatureLevel::SM5); } }; \
	IMPLEMENT_GLOBAL_SHADER(FHalden##Name##PS, "/Halden/BodyCam.usf", #Name "PS", SF_Pixel)
HALDEN_STEP(Sensor); HALDEN_STEP(Down); HALDEN_STEP(Up); HALDEN_STEP(Meter); HALDEN_STEP(Expose); HALDEN_STEP(Lens); HALDEN_STEP(Settle); HALDEN_STEP(Move); HALDEN_STEP(Code); HALDEN_STEP(Show); HALDEN_STEP(Plain); HALDEN_STEP(Gauge);

class FHaldenLensExtension : public FSceneViewExtensionBase
{
public:
	FHaldenLensExtension(const FAutoRegister& Reg) : FSceneViewExtensionBase(Reg) {}
	FHaldenLens Next; // game thread

	virtual void SetupViewFamily(FSceneViewFamily&) override {}
	virtual void SetupView(FSceneViewFamily&, FSceneView&) override {}
	virtual void BeginRenderViewFamily(FSceneViewFamily& Family) override
	{
		if (!Family.EngineShowFlags.Game) return;
		ENQUEUE_RENDER_COMMAND(HaldenLensSet)([Self = StaticCastSharedRef<FHaldenLensExtension>(AsShared()), S = Next](FRHICommandListImmediate&) { const bool Cut = Self->Now.bCut && !Self->bDrawn; const FVector3f Band = Self->Now.Band; const float Owed = Self->Now.Dt; const bool Kept = !Self->bDrawn; Self->Now = S; Self->Now.bCut |= Cut; if (Kept) { Self->Now.Dt += Owed; if (S.Band.Z < 0.5f) Self->Now.Band = Band; } Self->Rendered++; Self->bDrawn = false; }); // a frame that was not recorded leaves its time and its flash to the next one
		Next.bCut = false; Next.Band.Z = 0.f;
	}
	virtual bool IsActiveThisFrame_Internal(const FSceneViewExtensionContext& Context) const override { return Next.bOn && GEngine && GEngine->GameViewport && Context.Viewport == GEngine->GameViewport->Viewport; }
#if UE_VERSION_OLDER_THAN(5, 5, 0)
	virtual void SubscribeToPostProcessingPass(EPostProcessingPass Pass, FAfterPassCallbackDelegateArray& Out, bool bIsPassEnabled) override
#else
	virtual void SubscribeToPostProcessingPass(EPostProcessingPass Pass, const FSceneView& InView, FAfterPassCallbackDelegateArray& Out, bool bIsPassEnabled) override
#endif
	{
		if (Pass == EPostProcessingPass::MotionBlur) Out.Add(FAfterPassCallbackDelegate::CreateRaw(this, &FHaldenLensExtension::Take));
		if (Pass == EPostProcessingPass::Tonemap) Out.Add(FAfterPassCallbackDelegate::CreateRaw(this, &FHaldenLensExtension::Develop));
	}

private:
	FHaldenLens Now; bool bDrawn = false; int32 Sent = 0, Rendered = 0; FIntPoint Size = FIntPoint::ZeroValue; TRefCountPtr<IPooledRenderTarget> OldExposure, OldSensor, OldFrame, OldKept; // render thread
	FRDGTextureRef Raw = nullptr; FIntRect RawRect;

	static FScreenPassTexture Picture(FRDGBuilder& Graph, const FPostProcessMaterialInputs& In)
	{
#if UE_VERSION_OLDER_THAN(5, 4, 0)
		return In.GetInput(EPostProcessMaterialInput::SceneColor);
#else
		return FScreenPassTexture::CopyFromSlice(Graph, In.GetInput(EPostProcessMaterialInput::SceneColor));
#endif
	}
	/** The light itself, sharp and before Unreal makes a picture of it. */
	FScreenPassTexture Take(FRDGBuilder& Graph, const FSceneView& View, const FPostProcessMaterialInputs& In) { FScreenPassTexture C = Picture(Graph, In); Raw = C.Texture; RawRect = C.ViewRect; return C; }

	/** In place of Unreal's own picture. */
	FScreenPassTexture Develop(FRDGBuilder& Graph, const FSceneView& View, const FPostProcessMaterialInputs& In)
	{
		FScreenPassTexture C = Picture(Graph, In); FScreenPassRenderTarget Out = In.OverrideOutput;
		if (!Out.IsValid()) { FRDGTextureDesc D = C.Texture->Desc; D.Flags |= TexCreate_RenderTargetable | TexCreate_ShaderResource; D.Flags &= ~TexCreate_Presentable; Out = FScreenPassRenderTarget(Graph.CreateTexture(D, TEXT("Halden.Out")), C.ViewRect, ERenderTargetLoadAction::ENoAction); }
		if (!Raw || !In.SceneTextures.SceneTextures)
		{
			FHaldenPass* P = Graph.AllocParameters<FHaldenPass>(); const FIntPoint E = C.Texture->Desc.Extent, F = Out.ViewRect.Size(); P->Src = C.Texture; P->Smooth = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI(); P->ShowRect = FVector4f(Out.ViewRect.Min.X, Out.ViewRect.Min.Y, 1.f / F.X, 1.f / F.Y);
			P->SceneRect = FVector4f(float(C.ViewRect.Width()) / E.X, float(C.ViewRect.Height()) / E.Y, float(C.ViewRect.Min.X) / E.X, float(C.ViewRect.Min.Y) / E.Y); P->View = View.ViewUniformBuffer; P->RenderTargets[0] = Out.GetRenderTargetBinding();
			FGlobalShaderMap* PlainMap = GetGlobalShaderMap(View.GetFeatureLevel()); FPixelShaderUtils::AddFullscreenPass(Graph, PlainMap, RDG_EVENT_NAME("Plain"), TShaderMapRef<FHaldenPlainPS>(PlainMap), P, Out.ViewRect); return MoveTemp(Out);
		}
		RDG_EVENT_SCOPE(Graph, "HaldenBodyCam");
		FGlobalShaderMap* Map = GetGlobalShaderMap(View.GetFeatureLevel()); const FIntPoint Full = Out.ViewRect.Size(); int32 H = FMath::Clamp(FMath::Min(Now.Height, Full.Y), 64, 4096), W = FMath::Max(64, FMath::RoundToInt32(double(H) * Full.X / FMath::Max(1, Full.Y))); const FIntPoint R(W, H);
		const bool Fresh = Now.bCut || View.bCameraCut || Size != R || !OldExposure || !OldSensor;
		if (!Fresh && Now.Every > 0.f && Now.bCompress && OldFrame && Now.Dt < Now.Every - 0.004f) // between two recorded frames the last one stays up
		{
			FHaldenPass* P = Graph.AllocParameters<FHaldenPass>(); P->View = View.ViewUniformBuffer; P->Src = Graph.RegisterExternalTexture(OldFrame); P->Smooth = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI(); P->FullSize = FVector4f(W, H, 1.f / W, 1.f / H); P->ShowRect = FVector4f(Out.ViewRect.Min.X, Out.ViewRect.Min.Y, 1.f / Full.X, 1.f / Full.Y); P->RenderTargets[0] = Out.GetRenderTargetBinding();
			FPixelShaderUtils::AddFullscreenPass(Graph, Map, RDG_EVENT_NAME("Hold"), TShaderMapRef<FHaldenShowPS>(Map), P, Out.ViewRect); Raw = nullptr; return MoveTemp(Out);
		}
		Size = R; bDrawn = true; FRDGTextureRef Black = FRDGSystemTextures::Get(Graph).Black;
		auto Make = [&](FIntPoint S, EPixelFormat F, const TCHAR* Name) { return Graph.CreateTexture(FRDGTextureDesc::Create2D(S, F, FClearValueBinding::None, TexCreate_RenderTargetable | TexCreate_ShaderResource), Name); };
		auto Fill = [&](FHaldenPass* P, FIntPoint S) {
			P->View = View.ViewUniformBuffer; P->OutSize = FVector4f(S.X, S.Y, 1.f / S.X, 1.f / S.Y); P->FullSize = FVector4f(W, H, 1.f / W, 1.f / H); P->Smooth = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI(); P->Exact = P->DepthSampler = TStaticSamplerState<SF_Point, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
			const FIntPoint E = Raw->Desc.Extent; P->SceneRect = FVector4f(float(RawRect.Width()) / E.X, float(RawRect.Height()) / E.Y, float(RawRect.Min.X) / E.X, float(RawRect.Min.Y) / E.Y); P->ShowRect = FVector4f(Out.ViewRect.Min.X, Out.ViewRect.Min.Y, 1.f / Full.X, 1.f / Full.Y);
			P->Scene = Raw; P->Depth = In.SceneTextures.SceneTextures->GetParameters()->SceneDepthTexture; P->Src = P->LastExposure = P->Bloom = P->Local = P->Exposure = P->Prev = P->Last = P->Move = P->Kept = Black; P->Real = Now.Real; P->Mains = Now.Mains; P->Span = float(FMath::Clamp(Rendered, 1, 6));
			const float Dt = FMath::Max(Now.Dt / FMath::Max(1, Rendered), 1.f / 240.f); P->Roll = Fresh ? 0.f : FMath::Min(2.2f, 0.021f / Dt); P->Dt = Now.Dt; P->Fresh = Fresh ? 1.f : 0.f; P->Fisheye = Now.Fisheye; P->Rim = Now.Rim; P->Dark = Now.Dark; P->Time = FMath::Fmod(Now.Time, 1000.f); P->Dazed = Now.Dazed; P->Glitch = Now.Glitch; P->Flash = Now.Flash; P->Smudge = Now.Smudge;
			P->Levels = 6.f; P->Around = 3.f; P->Cover = Now.Cover; P->Sight = Now.Sight; P->SightIn = Now.SightIn; P->Band = Fresh ? FVector3f::ZeroVector : Now.Band; P->FaceN = Now.FaceN; P->WetLens = 0.f; for (int32 i = 0; i < 12; i++) { P->Drops[i] = Now.Drops[i]; if (Now.Drops[i].W > 0.02f) P->WetLens = 1.f; } for (int32 i = 0; i < 11; i++) P->Faces[i] = Now.Faces[i];
			P->Rounding = Now.Rounding * (1.f + 0.4f * Now.Real * FMath::Exp(-0.1f * Sent)); }; // a full picture costs so many bits that it comes out coarse and sharpens over the next few
		auto Draw = [&](auto Shader, const TCHAR* Name, FRDGTextureRef Dst, FIntPoint S, bool Add, TFunctionRef<void(FHaldenPass&)> Extra) {
			FHaldenPass* P = Graph.AllocParameters<FHaldenPass>(); Fill(P, S); Extra(*P); P->RenderTargets[0] = FRenderTargetBinding(Dst, Add ? ERenderTargetLoadAction::ELoad : ERenderTargetLoadAction::ENoAction);
			FPixelShaderUtils::AddFullscreenPass(Graph, Map, RDG_EVENT_NAME("%s", Name), Shader, P, FIntRect(FIntPoint::ZeroValue, S), Add ? TStaticBlendState<CW_RGBA, BO_Add, BF_One, BF_One>::GetRHI() : nullptr); };
		auto Old = [&](TRefCountPtr<IPooledRenderTarget>& T) { return T && !Fresh ? Graph.RegisterExternalTexture(T) : Black; };

		FRDGTextureRef Sensor = Make(R, PF_FloatRGBA, TEXT("Halden.Sensor")); Draw(TShaderMapRef<FHaldenSensorPS>(Map), TEXT("Sensor"), Sensor, R, false, [](FHaldenPass&) {});
		FRDGTextureRef B[6]; FIntPoint BS[6]; for (int32 i = 0; i < 6; i++) {
			BS[i] = FIntPoint(FMath::Max(1, W >> (i + 1)), FMath::Max(1, H >> (i + 1))); B[i] = Make(BS[i], PF_FloatRGBA, TEXT("Halden.Glow")); const FIntPoint F = i ? BS[i - 1] : R;
			Draw(TShaderMapRef<FHaldenDownPS>(Map), TEXT("Down"), B[i], BS[i], false, [&](FHaldenPass& P) { P.Src = i ? B[i - 1] : Sensor; P.SrcTexel = FVector2f(1.f / F.X, 1.f / F.Y); P.First = i ? 0.f : 1.f; }); }
		for (int32 i = 5; i > 0; i--) Draw(TShaderMapRef<FHaldenUpPS>(Map), TEXT("Up"), B[i - 1], BS[i - 1], true, [&](FHaldenPass& P) { P.Src = B[i]; P.SrcTexel = FVector2f(1.f / BS[i].X, 1.f / BS[i].Y); });
		const FIntPoint M(64, 64), One(2, 1); FRDGTextureRef Meter = Make(M, PF_A32B32G32R32F, TEXT("Halden.Meter")), Expo = Make(One, PF_A32B32G32R32F, TEXT("Halden.Exposure"));
		Draw(TShaderMapRef<FHaldenMeterPS>(Map), TEXT("Meter"), Meter, M, false, [&](FHaldenPass& P) { P.Src = Sensor; });
		Draw(TShaderMapRef<FHaldenExposePS>(Map), TEXT("Expose"), Expo, One, false, [&](FHaldenPass& P) { P.Src = Meter; P.LastExposure = Old(OldExposure); });
		FRDGTextureRef Shot = Make(R, PF_FloatRGBA, TEXT("Halden.Shot")); Draw(TShaderMapRef<FHaldenLensPS>(Map), TEXT("Lens"), Shot, R, false, [&](FHaldenPass& P) { P.Src = Sensor; P.Bloom = B[0]; P.Local = B[3]; P.Exposure = Expo; P.Prev = Old(OldSensor); });
		if (Now.Real > 0.f)
		{
			FRDGTextureRef Calm = Make(R, PF_FloatRGBA, TEXT("Halden.Settled")); const bool bFirst = Fresh || !OldKept; Draw(TShaderMapRef<FHaldenSettlePS>(Map), TEXT("Settle"), Calm, R, false, [&](FHaldenPass& P) { P.Src = Shot; P.Kept = bFirst ? Black : Old(OldKept); P.Exposure = Expo; P.Fresh = bFirst ? 1.f : 0.f; });
			Shot = Calm; Graph.QueueTextureExtraction(Calm, &OldKept);
		} else OldKept.SafeRelease();
		FRDGTextureRef Frame = Shot;
		if (Now.bCompress)
		{
			const FIntPoint MS((W + 15) / 16, (H + 15) / 16); FRDGTextureRef Moved = Make(MS, PF_FloatRGBA, TEXT("Halden.Move")), T[2] = { Make(R, PF_FloatRGBA, TEXT("Halden.WavesA")), Make(R, PF_FloatRGBA, TEXT("Halden.WavesB")) }; Frame = Make(R, PF_FloatRGBA, TEXT("Halden.Frame"));
			Draw(TShaderMapRef<FHaldenMovePS>(Map), TEXT("Move"), Moved, MS, false, [](FHaldenPass&) {}); const bool Key = Fresh || !OldFrame || Sent % 120 == 0; Sent = Key ? 1 : Sent + 1; FRDGTextureRef LastFrame = Key ? Black : Old(OldFrame);
			auto Code = [&](float Stage, FVector2f Dir, FRDGTextureRef From, FRDGTextureRef To) { Draw(TShaderMapRef<FHaldenCodePS>(Map), TEXT("Code"), To, R, false, [&](FHaldenPass& P) { P.Stage = Stage; P.Dir = Dir; P.Src = From; P.Last = LastFrame; P.Move = Moved; P.Key = Key ? 1.f : 0.f; }); };
			Code(0.f, FVector2f(1, 0), Shot, T[0]); Code(1.f, FVector2f(0, 1), T[0], T[1]); Code(2.f, FVector2f(1, 0), T[1], T[0]); Code(3.f, FVector2f(0, 1), T[0], Frame);
		}
		{ FHaldenPass* P = Graph.AllocParameters<FHaldenPass>(); Fill(P, R); P->Src = Frame; P->RenderTargets[0] = Out.GetRenderTargetBinding(); if (Now.bGauge) FPixelShaderUtils::AddFullscreenPass(Graph, Map, RDG_EVENT_NAME("Gauge"), TShaderMapRef<FHaldenGaugePS>(Map), P, Out.ViewRect); else FPixelShaderUtils::AddFullscreenPass(Graph, Map, RDG_EVENT_NAME("Show"), TShaderMapRef<FHaldenShowPS>(Map), P, Out.ViewRect); }
		Graph.QueueTextureExtraction(Expo, &OldExposure); Graph.QueueTextureExtraction(Sensor, &OldSensor); if (Now.bCompress) Graph.QueueTextureExtraction(Frame, &OldFrame); Rendered = 0; Raw = nullptr; return MoveTemp(Out);
	}
};

static TSharedPtr<FHaldenLensExtension, ESPMode::ThreadSafe> GHaldenLens;
uint32 HaldenLensBuilt() { return HaldenLensShape(); }

void FHaldenLens::Set(const FHaldenLens& Now)
{
	check(IsInGameThread()); if (!GEngine) return; if (!GHaldenLens) { GHaldenLens = FSceneViewExtensions::NewExtension<FHaldenLensExtension>(); FCoreDelegates::OnEnginePreExit.AddLambda([] { GHaldenLens.Reset(); }); }
	const bool Cut = GHaldenLens->Next.bCut; GHaldenLens->Next = Now; GHaldenLens->Next.bCut |= Cut;
}
