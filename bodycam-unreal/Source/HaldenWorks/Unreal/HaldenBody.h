// Puts a skeleton of the core onto a skinned mesh of Unreal. Each bone is moved by how far it has gone from its own rest pose, so it does not matter which way the importer turned the axes of the bones.
#pragma once
#include "HaldenBridge.h"
#include "Components/PoseableMeshComponent.h"

class FHaldenBody
{
public:
	void Bind(UPoseableMeshComponent* Mesh, const hw::Rig& Rig);
	/** This bone and everything on it shrinks to nothing: what a lens on your own chest must not see of you. */
	void Leave(const TCHAR* Name);
	/** Nothing left out any more. */
	void Whole() { for (int32 i = 0; i < Gone.Num(); i++) Gone[i] = false; }
	/** `Scale` is the height of this person against the model's. */
	void Pose(hw::Rig& Rig, const FVector& Anchor, double Scale = 1.0);
	/** How far the engine has any joint from where its bone should end, cm, as it is on screen now: more than a little and skin is being pulled like gum. */
	double Stretch(FString& Where) const;
	UPoseableMeshComponent* Mesh = nullptr; int32 Unknown = 0; double Off = 0; // bones the core does not have; how far the furthest joint is from where the core has it, cm
private:
	TArray<int32> Bone, Parent; TArray<FTransform> Ref, Local, Comp; TArray<bool> Gone;
};
