// The telescope on the rifle: a second camera behind its front glass, and the eyepiece that shows what it sees (Shaders/Scope.ush).
#pragma once
#include "HaldenBridge.h"

class AActor; class UMaterialInstanceDynamic; class UPrimitiveComponent; class USceneCaptureComponent2D; class USceneComponent; class UStaticMeshComponent; struct FPostProcessSettings;

class FHaldenScope
{
public:
	/** Eye: the glass you look into. Hide: what is too close to be more than a smear, your arms and the gun itself. */
	void Open(AActor* Owner, USceneComponent* Under, UStaticMeshComponent* Eye, const TArray<UPrimitiveComponent*>& Hide, TArray<TObjectPtr<UObject>>& Keep);
	/** Every picture. bHeld: the rifle is in your hands and to be seen; Up: 0 at the hip, 1 with the eye behind it; Like: how the main camera is set. */
	void Show(bool bHeld, double Up, const hw::M4& Gun, const hw::Cam& Cam, const FPostProcessSettings& Like, bool bBaked, float Dt);
	int32 Pictures = 0; // it has taken
	/** For the body camera, which sees the picture in there sharp although the glass is close: where the glass is in a picture this high (tangent of half the angle) and wide. */
	bool Seen(const hw::M4& Gun, const hw::Cam& Cam, double High, double Aspect, FVector4f& Mid, FVector4f& In) const;

private:
	USceneCaptureComponent2D* Camera = nullptr; UMaterialInstanceDynamic* Glass = nullptr; float Since = 1e3f, Lit = 0.f, Slow = 1.f / 60.f; bool bSet = false, bHalf = false;
};
