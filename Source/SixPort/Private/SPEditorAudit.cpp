#include "SPLogisticsTower.h"
#if WITH_EDITOR
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "StaticMeshResources.h"
#include "PhysicsEngine/BodySetup.h"
#include "HAL/IConsoleManager.h"
#include "Animation/Skeleton.h"
#include "Components/StaticMeshComponent.h"

namespace
{
void VerifyImportedModels()
{
    int32 Errors=0;
    for(const TCHAR* Key:{TEXT("S1"),TEXT("R1"),TEXT("S2"),TEXT("R2")})
    {
        const FString ID(Key);
        const FString Base=TEXT("/SixPort/Models/");
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,*(Base+TEXT("SM_Tower_")+ID+TEXT(".SM_Tower_")+ID));
        auto* Arm=LoadObject<USkeletalMesh>(nullptr,*(Base+TEXT("SK_Berth_")+ID+TEXT(".SK_Berth_")+ID));
        auto* Anim=LoadObject<UAnimSequence>(nullptr,*(Base+TEXT("SK_Berth_")+ID+TEXT("_Anim.SK_Berth_")+ID+TEXT("_Anim")));
        if(!Mesh || !Arm || !Anim || !Mesh->GetRenderData() || Mesh->GetRenderData()->LODResources.IsEmpty())
        {
            UE_LOG(LogTemp,Error,TEXT("[SixPortAudit] %s missing mesh data"),Key);
            Errors++;continue;
        }
        auto& LOD=Mesh->GetRenderData()->LODResources[0];
        auto& Positions=LOD.VertexBuffers.PositionVertexBuffer;
        auto& Paint=LOD.VertexBuffers.ColorVertexBuffer;
        int32 Front=0,Back=0;
        TSet<uint32> Palette;
        for(uint32 Index=0;Index<Positions.GetNumVertices();Index++)
        {
            const auto P=Positions.VertexPosition(Index);
            if(FMath::Abs(P.X)<150.f && P.Z>357.f && P.Z<400.f)
            {
                if(P.Y<-777.f)Front++;
                if(P.Y>777.f)Back++;
            }
            if(Index<Paint.GetNumVertices())Palette.Add(Paint.VertexColor(Index).DWColor());
        }
        const auto& Skel=Anim->GetSkeleton()->GetReferenceSkeleton();
        int32 Carrier=Skel.FindBoneIndex(FName(ID.EndsWith(TEXT("1"))?TEXT("table"):TEXT("probe")));
        auto At=[&](double Frame)
        {
            FTransform Result=FTransform::Identity;
            const FAnimExtractContext Query((Frame-1.)/24.);
            for(int32 Bone=Carrier;Bone>=0;Bone=Skel.GetParentIndex(Bone))
            {
                FTransform Local;
                Anim->GetBoneTransform(Local,FSkeletonPoseBoneIndex(Bone),Query,true);
                Result=Result*Local;
            }
            return Result.GetLocation();
        };
        const FVector Rest=At(1),Handoff=At(134),End=At(299);
        FTransform Reference=FTransform::Identity;
        for(int32 Bone=Carrier;Bone>=0;Bone=Skel.GetParentIndex(Bone)) Reference=Reference*Skel.GetRefBonePose()[Bone];
        UE_LOG(LogTemp,Display,TEXT("[SixPortAudit] %s reference=%s"),Key,*Reference.GetLocation().ToString());
        int32 Hulls=Mesh->GetBodySetup()?Mesh->GetBodySetup()->AggGeom.BoxElems.Num():0;
        UE_LOG(LogTemp,Display,TEXT("[SixPortAudit] %s verts=%u colors=%d pivot -Y/+Y=%d/%d collision=%d keys=%d bones=%d rest=%s transfer=%s end=%s"),
            Key,Positions.GetNumVertices(),Palette.Num(),Front,Back,Hulls,Anim->GetNumberOfSampledKeys(),Skel.GetNum(),*Rest.ToString(),*Handoff.ToString(),*End.ToString());
        if(Palette.Num()<4 || Hulls<8 || Carrier==INDEX_NONE || !Rest.Equals(End,1.) || FMath::Abs(Handoff.Y-1800.)>2. || Back<=Front || Arm->GetBounds().Origin.Y<0 || !Reference.GetLocation().Equals(Rest,1.))
            Errors++;
    }
    UE_LOG(LogTemp,Display,TEXT("[SixPortAudit] completed errors=%d"),Errors);
}
}
void RunSixPortEditorAudit(){VerifyImportedModels();}
#endif

