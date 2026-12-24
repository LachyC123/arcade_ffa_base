// Puts a skeleton of the core onto a skinned mesh of Unreal. Each bone is moved by how far it has gone from its own rest pose, so it does not matter which way the importer turned the axes of the bones.
#pragma once
#include "HaldenBridge.h"
#include "Components/PoseableMeshComponent.h"

class FHaldenBody
{
public:
	void Bind(UPoseableMeshComponent* Mesh, const hw::Rig& Rig);
	/** `Scale` is the height of this person against the model's. */
	void Pose(hw::Rig& Rig, const FVector& Anchor, double Scale = 1.0);
	UPoseableMeshComponent* Mesh = nullptr; int32 Unknown = 0; double Off = 0; // bones the core does not have; how far the furthest joint is from where the core has it, cm
private:
	TArray<int32> Bone, Parent; TArray<FTransform> Ref, Local, Comp;
};
