#include "WightSurface.h"

#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "FellWight.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkinWeightVertexBuffer.h"

namespace
{
	EWightSurface Finish(const FString& Slot)
	{
		for (const TCHAR* Metal : {TEXT("Iron"), TEXT("Polish"), TEXT("Gilt"), TEXT("Black"), TEXT("Pallor")})
		{
			if (Slot.StartsWith(Metal)) { return EWightSurface::Armour; }
		}
		return EWightSurface::Flesh;
	}

	// First contact is either an endpoint passing through a face, or the
	// moving edge meeting a triangle edge. Solve the latter at the times
	// the two lines are coplanar, then check the finite segment lengths.
	struct FBladeSweep
	{
		FVector Base, Tip, BaseDelta, TipDelta;
		double Time = 2.;
		FVector Point = FVector::ZeroVector;

		void Edge(const FVector& P, const FVector& Q)
		{
			const FVector R = Q - P;
			const FVector N = (Tip - Base).Cross(R);
			const FVector D = (TipDelta - BaseDelta).Cross(R);
			const double A = D.Dot(BaseDelta);
			const double B = D.Dot(Base - P) + N.Dot(BaseDelta);
			const double C = N.Dot(Base - P);
			const auto CheckTime = [&](double T)
			{
				if (T < 0. || T > 1. || T >= Time) { return; }
				FVector OnBlade, OnEdge;
				FMath::SegmentDistToSegmentSafe(Base + T*BaseDelta, Tip + T*TipDelta, P, Q, OnBlade, OnEdge);
				if (FVector::DistSquared(OnBlade, OnEdge) < 1.e-6) { Time = T; Point = OnEdge; }
			};
			if (FMath::Abs(A) < 1.e-10)
			{
				if (FMath::Abs(B) > 1.e-10) { CheckTime(-C / B); }
				return;
			}
			const double Discriminant = B*B - 4.*A*C;
			if (Discriminant < 0.) { return; }
			const double Root = FMath::Sqrt(Discriminant);
			CheckTime((-B - Root) / (2.*A));
			CheckTime((-B + Root) / (2.*A));
		}

		bool Face(const FVector& A, const FVector& B, const FVector& C)
		{
			const double Before = Time;
			FVector Contact, Normal;
			if (FMath::SegmentTriangleIntersection(Base, Tip, A, B, C, Contact, Normal))
			{
				Time = 0.;
				Point = Contact;
				return true;
			}
			const auto End = [&](const FVector& Start, const FVector& Delta)
			{
				if (Delta.SizeSquared() <= UE_SMALL_NUMBER ||
					!FMath::SegmentTriangleIntersection(Start, Start + Delta, A, B, C, Contact, Normal)) { return; }
				const double T = (Contact - Start).Dot(Delta) / Delta.SizeSquared();
				if (T < Time) { Time = FMath::Clamp(T, 0., 1.); Point = Contact; }
			};
			End(Base, BaseDelta);
			End(Tip, TipDelta);
			Edge(A, B);
			Edge(B, C);
			Edge(C, A);
			return Time < Before;
		}
	};
}

bool FWightSkin::Bind(const USkeletalMesh& Asset)
{
	const auto* Data = Asset.GetResourceForRendering();
	if (!Data || Data->LODRenderData.IsEmpty()) { return false; }
	const auto& LOD = Data->LODRenderData[0];
	const auto& Positions = LOD.StaticVertexBuffers.PositionVertexBuffer;
	const auto* SkinData = LOD.GetSkinWeightVertexBuffer();
	const auto* Indices = LOD.MultiSizeIndexContainer.GetIndexBuffer();
	if (!SkinData || !SkinData->GetDataVertexBuffer()->GetWeightData() || !Positions.GetVertexData() ||
		!Indices || !Indices->GetResourceDataSize()) { return false; }
	const auto& Inverse = Asset.GetRefBasesInvMatrix();
	const int32 Blade = Asset.GetRefSkeleton().FindBoneIndex(TEXT("Blade"));
	Bones.SetNum(Inverse.Num());
	Vertices.SetNum(Positions.GetNumVertices());
	Weights.Reserve(Vertices.Num());
	Faces.Reserve(Indices->Num() / 3);
	for (const FSkelMeshRenderSection& Section : LOD.RenderSections)
	{
		if (Section.bDisabled || !Section.NumTriangles) { continue; }
		// Loose cloth can lead the limb by several centimetres. Let the
		// sweep reach the skin or plate underneath before consuming a hit.
		const FString Slot = Asset.GetMaterials()[Section.MaterialIndex].MaterialSlotName.ToString();
		if (Slot.StartsWith(TEXT("Rag")) || Slot.StartsWith(TEXT("Belt"))) { continue; }
		const auto Surface = Finish(Slot);
		for (uint32 I = Section.BaseVertexIndex; I < Section.BaseVertexIndex + Section.NumVertices; ++I)
		{
			FVertex& V = Vertices[I];
			V.First = Weights.Num();
			uint32 Total = 0, Strongest = 0;
			for (int32 J = 0; J < Section.MaxBoneInfluences; ++J)
			{
				const uint16 Value = SkinData->GetBoneWeight(I, J);
				if (!Value) { continue; }
				const int32 Index = SkinData->GetBoneIndex(I, J);
				if (!Section.BoneMap.IsValidIndex(Index)) { return false; }
				const int32 Bone = Section.BoneMap[Index];
				if (!Inverse.IsValidIndex(Bone)) { return false; }
				const FVector3f Local(Inverse[Bone].TransformPosition(Positions.VertexPosition(I)));
				Weights.Add(FWeight{Local, float(Value), Bone});
				if (Value > Strongest) { Strongest = Value; V.Main = Bone; }
				Total += Value;
			}
			if (!Total) { return false; }
			V.Count = Weights.Num() - V.First;
			for (int32 J = V.First; J < Weights.Num(); ++J) { Weights[J].Value /= float(Total); }
		}

		// The render index buffer already groups nearby triangles for the GPU
		// vertex cache. Reuse that order instead of building a second mesh.
		for (uint32 I = 0; I < Section.NumTriangles; ++I)
		{
			if (I % 48 == 0) { Pages.AddDefaulted_GetRef().Start = Faces.Num(); }
			FPage& Page = Pages.Last();
			const uint32 K = Section.BaseIndex + 3*I;
			const uint32 A = Indices->Get(K), B = Indices->Get(K+1), C = Indices->Get(K+2);
			const bool bWeapon = Vertices[A].Main == Blade && Vertices[B].Main == Blade && Vertices[C].Main == Blade;
			Faces.Add(FFace{A, B, C, K / 3, bWeapon ? EWightSurface::Guard : Surface});
			Page.End = Faces.Num();
			for (const uint32 Corner : {A,B,C})
			{
				const FVertex& V = Vertices[Corner];
				for (int32 J = V.First; J < V.First + V.Count; ++J)
				{
					const FWeight& W = Weights[J];
					FBound* Bound = Page.Bounds.FindByPredicate([&](const FBound& Entry) { return Entry.Bone == W.Bone; });
					if (!Bound) { Bound = &Page.Bounds.Add_GetRef(FBound{W.Bone}); }
					Bound->Local += W.Local;
				}
			}
		}
	}
	UE_LOG(LogTemp, Display, TEXT("Wight: blade query bound %d triangles, %d vertices in %d pages"),
		Faces.Num(), Vertices.Num(), Pages.Num());
	return !Faces.IsEmpty();
}

FVector3f FWightSkin::Skin(uint32 Index)
{
	FVertex& V = Vertices[Index];
	if (V.Updated == Pose) { return V.Position; }
	V.Updated = Pose;
	V.Position = FVector3f::ZeroVector;
	for (int32 J = V.First; J < V.First + V.Count; ++J)
	{
		const FWeight& W = Weights[J];
		V.Position += FVector3f(Bones[W.Bone].TransformPosition(W.Local)) * W.Value;
	}
	return V.Position;
}

bool FWightSkin::Sweep(UPoseableMeshComponent& Body, bool bIntercept, const FVector& PrevBase, const FVector& PrevTip,
	const FVector& NextBase, const FVector& NextTip, FHitResult& Hit)
{
	if (Updated != Pose)
	{
		Updated = Pose;
		for (int32 I = 0; I < Bones.Num(); ++I) { Bones[I] = FMatrix44f(Body.GetBoneTransform(I).ToMatrixWithScale()); }
		for (FPage& Page : Pages)
		{
			Page.World.Init();
			for (const FBound& Bound : Page.Bounds) { Page.World += Bound.Local.TransformBy(Bones[Bound.Bone]); }
		}
	}
	FBladeSweep SweepPath{PrevBase, PrevTip, NextBase - PrevBase, NextTip - PrevTip};
	const FVector3f From((PrevBase + NextBase) * .5), To((PrevTip + NextTip) * .5);
	const FVector3f Extent(SweepPath.BaseDelta.GetAbs().ComponentMax(SweepPath.TipDelta.GetAbs()) * .5 + FVector(.001));
	const FVector3f Axis = To - From;
	const FVector3f Reciprocal = Axis.Reciprocal();
	const FFace* Best = nullptr;
	for (const FPage& Page : Pages)
	{
		if (!FMath::LineBoxIntersection(Page.World.ExpandBy(Extent), From, To, Axis, Reciprocal)) { continue; }
		for (int32 I = Page.Start; I < Page.End; ++I)
		{
			const FFace& Face = Faces[I];
			if (!bIntercept && Face.Surface == EWightSurface::Guard) { continue; }
			const FVector3f A = Skin(Face.A), B = Skin(Face.B), C = Skin(Face.C);
			FBox3f Bounds(A.ComponentMin(B).ComponentMin(C), A.ComponentMax(B).ComponentMax(C));
			if (!FMath::LineBoxIntersection(Bounds.ExpandBy(Extent), From, To, Axis, Reciprocal)) { continue; }
			if (SweepPath.Face(FVector(A), FVector(B), FVector(C))) { Best = &Face; }
			if (SweepPath.Time == 0.) { break; }
		}
		if (SweepPath.Time == 0.) { break; }
	}
	if (!Best) { return false; }
	const FVector A(Skin(Best->A)), B(Skin(Best->B)), C(Skin(Best->C));
	FVector Normal = (B - A).Cross(C - A).GetSafeNormal();
	const FVector& P = SweepPath.Point;
	const FVector Along = FMath::Lerp(PrevTip - PrevBase, NextTip - NextBase, SweepPath.Time);
	const double U = (P - PrevBase - SweepPath.Time*SweepPath.BaseDelta).Dot(Along) / FMath::Max(1.e-8, Along.SizeSquared());
	if (Normal.Dot(FMath::Lerp(SweepPath.BaseDelta, SweepPath.TipDelta, U)) > 0.) { Normal = -Normal; }
	const FVector Bary = FMath::ComputeBaryCentric2D(P, A, B, C);
	TArray<float, TInlineAllocator<64>> Amounts;
	Amounts.AddZeroed(Bones.Num());
	const uint32 Indices[] = {Best->A, Best->B, Best->C};
	int32 Strongest = Vertices[Best->A].Main;
	for (int32 I = 0; I < 3; ++I)
	{
		const FVertex& V = Vertices[Indices[I]];
		for (int32 J = V.First; J < V.First + V.Count; ++J)
		{
			const FWeight& W = Weights[J];
			Amounts[W.Bone] += W.Value * float(Bary[I]);
			if (Amounts[W.Bone] > Amounts[Strongest]) { Strongest = W.Bone; }
		}
	}
	Hit = FHitResult(Body.GetOwner(), &Body, P, Normal);
	Hit.bBlockingHit = true;
	Hit.Time = float(SweepPath.Time);
	Hit.FaceIndex = int32(Best->Index);
	Hit.BoneName = Body.GetBoneName(Strongest);
	Hit.Item = int32(Best->Surface);
	Hit.TraceStart = FMath::Lerp(PrevBase, PrevTip, U);
	Hit.TraceEnd = FMath::Lerp(NextBase, NextTip, U);
	Hit.Distance = float(FVector::Dist(P, Hit.TraceStart));
	return true;
}
