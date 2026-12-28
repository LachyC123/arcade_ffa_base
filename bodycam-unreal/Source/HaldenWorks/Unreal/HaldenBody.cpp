#include "HaldenBody.h"
#include "Engine/SkeletalMesh.h"
#include "ReferenceSkeleton.h"

void FHaldenBody::Bind(UPoseableMeshComponent* InMesh, const hw::Rig& Rig)
{
	Mesh = InMesh; Bone.Reset(); Parent.Reset(); Gone.Reset(); Ref.Reset(); Local.Reset(); Unknown = 0; Off = 0; if (!Mesh || !Mesh->GetSkinnedAsset()) return;
	const FReferenceSkeleton& S = Mesh->GetSkinnedAsset()->GetRefSkeleton(); const TArray<FTransform>& Rest = S.GetRefBonePose();
	for (int32 i = 0; i < S.GetNum(); i++)
	{
		const int32 P = S.GetParentIndex(i); const auto Found = Rig.ids.find(std::string(TCHAR_TO_UTF8(*S.GetBoneName(i).ToString()))); const int32 B = Found == Rig.ids.end() ? -1 : Found->second;
		Bone.Add(B); Parent.Add(P); Gone.Add(false); Local.Add(Rest[i]); Ref.Add(P >= 0 ? Rest[i] * Ref[P] : Rest[i]); if (B < 0) { if (i > 0) Unknown++; } else Off = FMath::Max(Off, FVector::Dist(Ref[i].GetLocation(), Halden::Spot(Rig.rest[(size_t)B].p)));
	}
	Comp = Ref;
}

void FHaldenBody::Leave(const TCHAR* Name)
{
	if (!Mesh || !Mesh->GetSkinnedAsset()) return; const int32 At = Mesh->GetSkinnedAsset()->GetRefSkeleton().FindBoneIndex(FName(Name));
	for (int32 i = 0; i < Bone.Num(); i++) if (i == At || (Parent[i] >= 0 && Gone[Parent[i]])) Gone[i] = true; // parents always come before their children
}

void FHaldenBody::Pose(hw::Rig& Rig, const FVector& Middle, double Scale)
{
	if (!Mesh || !Bone.Num() || !Mesh->GetSkinnedAsset()) return; const FVector Anchor = Middle - Mesh->GetSkinnedAsset()->GetBounds().Origin; Rig.root.world(); // the fingers and all else that was only turned, not placed: the browser does this on its own before it draws
	Mesh->SetWorldLocationAndRotation(Anchor, FQuat::Identity);
	if (Mesh->BoneSpaceTransforms.Num() != Bone.Num()) return;
	for (int32 i = 0; i < Bone.Num(); i++)
	{
		if (Bone[i] < 0) { Comp[i] = Parent[i] >= 0 ? Local[i] * Comp[Parent[i]] : FTransform::Identity; continue; }
		hw::V3 P, S; hw::Q4 Q; Rig.list[(size_t)Bone[i]]->w.split(P, Q, S); const hw::Rest& R = Rig.rest[(size_t)Bone[i]]; const hw::Q4 D = Q * R.q.inv();
		// Everything that hangs on this bone, wherever it was at rest, turned about the bone's joint and set down at its new place.
		FTransform Move(Halden::Turn(D), Halden::Spot(P) - Halden::Turn(D).RotateVector(Halden::Spot(R.p) * Scale) - Anchor, FVector(Scale)); Comp[i] = Ref[i] * Move;
	}
	for (int32 i = 0; i < Bone.Num(); i++)
	{
		FTransform& To = Mesh->BoneSpaceTransforms[i]; if (Gone[i] && Parent[i] >= 0 && Gone[Parent[i]]) { To = FTransform::Identity; continue; }
		To = Parent[i] >= 0 ? Comp[i].GetRelativeTransform(Comp[Parent[i]]) : Comp[i]; if (Gone[i]) To.SetScale3D(FVector::ZeroVector);
	}
	Mesh->RefreshBoneTransforms();
}

double FHaldenBody::Stretch(FString& Where) const
{
	double Worst = 0; if (!Mesh || !Mesh->GetSkinnedAsset()) return Worst; const TArray<FTransform>& Now = Mesh->GetComponentSpaceTransforms(); if (Now.Num() != Bone.Num()) return Worst;
	for (int32 i = 0; i < Bone.Num(); i++)
	{
		const int32 P = Parent[i]; if (P < 1 || Gone[i] || Gone[P]) continue; // the hips do travel against the root
		const double By = FMath::Abs(FVector::Dist(Now[i].GetLocation(), Now[P].GetLocation()) - FVector::Dist(Ref[i].GetLocation(), Ref[P].GetLocation())); if (By > Worst) { Worst = By; Where = Mesh->GetSkinnedAsset()->GetRefSkeleton().GetBoneName(i).ToString(); }
	}
	return Worst;
}
