#include "RifleBodyAnimInstance.h"
#include "RifleViewCharacter.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "TwoBoneIK.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/ConstructorHelpers.h"

struct FRifleBodyProxy : FAnimInstanceProxy
{
    using FAnimInstanceProxy::FAnimInstanceProxy;
    TArray<UAnimSequence*> Animations;
    TArray<FTransform> ArmPose;
    TArray<int32> ArmMapping;
    FTransform LeftHandToRight;
    bool bHasHandTargets = false;
    float Clock = 0, GaitTime = 0, WalkTime = 0, AirTime = 0, LandTime = 1, Speed = 0, AirWeight = 0, AimPitch = 0;
    bool bInAir = false, bCrouched = false;
    float CrouchProgress = 0;
    float AimWeight = 0, WalkPhase = 0;
    FVector2D Travel = FVector2D(1, 0);

    virtual void PreUpdate(UAnimInstance* Instance, float Dt) override
    {
        FAnimInstanceProxy::PreUpdate(Instance, Dt);
        auto* Character = Cast<ARifleViewCharacter>(Instance->TryGetPawnOwner());
        if (!Character) return;
        Animations.Reset();
        for (UAnimSequence* Sequence : CastChecked<URifleBodyAnimInstance>(Instance)->MovementAnimations) Animations.Add(Sequence);
        bCrouched = Character->bIsCrouched;
        CrouchProgress = FMath::Clamp(CrouchProgress + (bCrouched ? Dt/.8f : -Dt/.6f),0.f,1.f);
        Speed = Character->GetVelocity().Size2D();
        AimWeight = FMath::FInterpTo(AimWeight, Character->bAiming ? 1.f : 0.f, Dt, 12.f);
        const FVector LocalVelocity = Character->GetActorRotation().UnrotateVector(Character->GetVelocity());
        if (Speed > 10.f)
            Travel = FMath::Vector2DInterpTo(Travel,FVector2D(LocalVelocity.X,LocalVelocity.Y)/Speed,Dt,10.f);
        WalkPhase = FMath::Fmod(WalkPhase + Dt * Speed / 400.f, 1.f);
        const bool bFalling = Character->GetCharacterMovement()->IsFalling();
        if (bFalling && !bInAir) AirTime = 0;
        if (!bFalling && bInAir) LandTime = 0;
        bInAir = bFalling;
        Clock += Dt; AirTime += Dt; LandTime += Dt;
        const float SprintRate = FMath::Lerp(1.f, .60f, FMath::Clamp((Speed - 600.f) / 600.f, 0.f, 1.f));
        const float GaitStep = Dt * FMath::Clamp(Speed / 550.f, .5f, 2.2f) * SprintRate;
        GaitTime += GaitStep;
        WalkTime += GaitStep;
        AimPitch = FMath::Clamp(FRotator::NormalizeAxis(Character->GetBaseAimRotation().Pitch), -65.f, 65.f);
        AirWeight = FMath::FInterpTo(AirWeight, bInAir ? 1.f : 0.f, Dt, 14.f);
        auto* Arms = Character->FirstPersonHands.Get();
        auto* Body = Character->GetMesh();
        if (!Arms || !Arms->GetSkeletalMeshAsset() || !Body->GetSkeletalMeshAsset()) return;
        ArmPose = Arms->GetBoneSpaceTransforms();
        bHasHandTargets = Arms->GetBoneIndex(TEXT("hand_r")) != INDEX_NONE && Arms->GetBoneIndex(TEXT("hand_l")) != INDEX_NONE;
        if (bHasHandTargets)
            LeftHandToRight = Arms->GetSocketTransform(TEXT("hand_l"), RTS_Component).GetRelativeTransform(Arms->GetSocketTransform(TEXT("hand_r"), RTS_Component));
        const FReferenceSkeleton& Ref = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
        if (ArmMapping.Num() != Ref.GetNum())
        {
            ArmMapping.Init(INDEX_NONE, Ref.GetNum());
            for (int32 I = 0; I < Ref.GetNum(); ++I)
            {
                int32 Parent = I;
                bool bArm = false;
                while (Parent != INDEX_NONE)
                {
                    const FName Name = Ref.GetBoneName(Parent);
                    if (Name == TEXT("clavicle_l") || Name == TEXT("clavicle_r")) { bArm = true; break; }
                    Parent = Ref.GetParentIndex(Parent);
                }
                if (bArm) ArmMapping[I] = Arms->GetBoneIndex(Ref.GetBoneName(I));
            }
        }
    }

    void Sample(FPoseContext& Pose, int32 Index, float Time, bool bLoop = true)
    {
        Pose.ResetToRefPose();
        if (!Animations.IsValidIndex(Index) || !Animations[Index]) return;
        UAnimSequence* Sequence = Animations[Index];
        const double Position = bLoop ? FMath::Fmod(FMath::Fmod(Time, FMath::Max(Sequence->GetPlayLength(), .001f)) + Sequence->GetPlayLength(), FMath::Max(Sequence->GetPlayLength(), .001f)) : FMath::Clamp(Time, 0.f, Sequence->GetPlayLength());
        FAnimationPoseData Data(Pose);
        Sequence->GetAnimationPose(Data, FAnimExtractContext(Position, false));
        // CharacterMovement owns translation; imported root travel must not move the mesh off its capsule.
        const FCompactPoseBoneIndex Root(0);
        Pose.Pose[Root] = Pose.Pose.GetBoneContainer().GetRefPoseTransform(Root);
    }

    void Blend(FPoseContext& Base, FPoseContext& Other, float OtherWeight)
    {
        FPoseContext Result(this);
        FAnimationPoseData A(Base), B(Other), R(Result);
        FAnimationRuntime::BlendTwoPosesTogether(A, B, 1.f - OtherWeight, R);
        Base = MoveTemp(Result);
    }

    FTransform FitArm(FCompactPose& Pose, FCSPose<FCompactPose>& CS, FCompactPoseBoneIndex Hand, const FTransform& Target, float ElbowSide)
    {
        const auto Lower = Pose.GetParentBoneIndex(Hand);
        const auto Upper = Pose.GetParentBoneIndex(Lower);
        const auto Shoulder = Pose.GetParentBoneIndex(Upper);
        FTransform A = CS.GetComponentSpaceTransform(Upper);
        FTransform B = CS.GetComponentSpaceTransform(Lower);
        FTransform C = CS.GetComponentSpaceTransform(Hand);
        const FVector Pole = B.GetTranslation() + FVector(ElbowSide * 12.f, 4.f, 0.f);
        AnimationCore::SolveTwoBoneIK(A, B, C, Pole, Target.GetTranslation(), false, 1., 1.);
        C.SetRotation(Target.GetRotation());
        Pose[Upper] = A.GetRelativeTransform(CS.GetComponentSpaceTransform(Shoulder));
        Pose[Lower] = B.GetRelativeTransform(A);
        Pose[Hand] = C.GetRelativeTransform(B);
        return C;
    }

    void CopyLegs(FPoseContext& Base, const FPoseContext& Legs)
    {
        const FBoneContainer& Bones = Base.Pose.GetBoneContainer();
        const auto& Ref = Bones.GetReferenceSkeleton();
        for (const FName Name : {FName(TEXT("pelvis")),FName(TEXT("thigh_l")),FName(TEXT("thigh_r")),
            FName(TEXT("calf_l")),FName(TEXT("calf_r")),FName(TEXT("foot_l")),FName(TEXT("foot_r")),
            FName(TEXT("ball_l")),FName(TEXT("ball_r"))})
        {
            const int32 Index = Ref.FindBoneIndex(Name);
            if (Index == INDEX_NONE) continue;
            const auto Bone = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Index));
            if (Bone != INDEX_NONE) Base.Pose[Bone] = Legs.Pose[Bone];
        }
    }

    virtual bool Evaluate(FPoseContext& Output) override
    {
        FPoseContext Walk(this), Run(this), Air(this), Fall(this), Land(this);
        Sample(Output, 0, Clock);
        const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
        const auto Chest = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetReferenceSkeleton().FindBoneIndex(TEXT("spine_03"))));
        FQuat IdleChest = FQuat::Identity;
        if (Chest != INDEX_NONE && AimWeight > KINDA_SMALL_NUMBER)
        {
            FCSPose<FCompactPose> Idle;
            Idle.InitPose(Output.Pose);
            IdleChest = Idle.GetComponentSpaceTransform(Chest).GetRotation();
        }
        Sample(Walk, 1, WalkTime);
        Sample(Run, 2, GaitTime);
        if (Speed > 1.f && Animations.Num() >= 10)
        {
            // The four rifle clips have different lengths and left-foot contact phases.
            const float Sector = FRotator::ClampAxis(FMath::RadiansToDegrees(FMath::Atan2(Travel.Y,Travel.X))) / 90.f;
            const int32 A = FMath::FloorToInt(Sector) % 4, B = (A+1) % 4;
            constexpr float Offsets[] = {0.f,.25f,0.f,.125f};
            if (Animations[6+A] && Animations[6+B])
            {
                FPoseContext Legs(this), Other(this);
                Sample(Legs,6+A,(WalkPhase+Offsets[A])*Animations[6+A]->GetPlayLength());
                Sample(Other,6+B,(WalkPhase+Offsets[B])*Animations[6+B]->GetPlayLength());
                Blend(Legs,Other,FMath::Frac(Sector));
                CopyLegs(Walk,Legs);
            }
        }
        Blend(Output, Walk, FMath::Clamp(Speed / 250.f, 0.f, 1.f));
        Blend(Output, Run, FMath::Clamp((Speed - 350.f) / 400.f, 0.f, 1.f) * (1.f - AimWeight));
        if (CrouchProgress > 0.f)
        {
            FPoseContext Low(this);
            if (CrouchProgress < 1.f)
            {
                const int32 Transition = bCrouched ? 11 : 12;
                Sample(Low,Transition,(bCrouched ? CrouchProgress : 1.f-CrouchProgress)*Animations[Transition]->GetPlayLength(),false);
            }
            else
            {
                Sample(Low,10,Clock);
                if (Speed > 1.f)
                {
                    const float Sector = FRotator::ClampAxis(FMath::RadiansToDegrees(FMath::Atan2(Travel.Y,Travel.X))) / 90.f;
                    const int32 A = 13 + FMath::FloorToInt(Sector)%4, B = 13 + (A-12)%4;
                    FPoseContext Step(this), Other(this);
                    Sample(Step,A,WalkPhase*Animations[A]->GetPlayLength());
                    Sample(Other,B,WalkPhase*Animations[B]->GetPlayLength());
                    Blend(Step,Other,FMath::Frac(Sector));
                    Blend(Low,Step,FMath::Clamp(Speed/150.f,0.f,1.f));
                }
            }
            CopyLegs(Output,Low);
        }
        // Crossfade takeoff into falling instead of switching poses on a single frame.
        Sample(Air, 3, AirTime, false);
        Sample(Fall, 4, FMath::Max(AirTime - .22f, 0.f));
        const float FallAlpha = FMath::SmoothStep(.22f, .52f, AirTime);
        Blend(Air, Fall, FallAlpha);
        Blend(Output, Air, AirWeight);
        if (!bInAir && LandTime < .2f)
        {
            Sample(Land, 5, LandTime, false);
            Blend(Output, Land, (1.f - LandTime / .2f) * .6f);
        }
        // Let the hips turn with the stride while the shoulders stay on the sight line.
        if (Chest != INDEX_NONE && AimWeight > KINDA_SMALL_NUMBER)
        {
            FCSPose<FCompactPose> Gait;
            Gait.InitPose(Output.Pose);
            const FQuat Correction = IdleChest * Gait.GetComponentSpaceTransform(Chest).GetRotation().Inverse();
            const auto Mid = Output.Pose.GetParentBoneIndex(Chest);
            const auto Lower = Output.Pose.GetParentBoneIndex(Mid);
            const FQuat Step = FQuat::Slerp(FQuat::Identity, Correction, AimWeight / 3.f);
            for (auto Bone : {Lower, Mid, Chest})
            {
                const FQuat Parent = Gait.GetComponentSpaceTransform(Output.Pose.GetParentBoneIndex(Bone)).GetRotation();
                Output.Pose[Bone].SetRotation(Parent.Inverse() * Step * Parent * Output.Pose[Bone].GetRotation());
            }
        }
        // Keep the target's limb lengths while reusing the rifle's animated arm rotations.
        for (FCompactPoseBoneIndex I : Output.Pose.ForEachBoneIndex())
        {
            const int32 MeshIndex = Bones.MakeMeshPoseIndex(I).GetInt();
            if (ArmMapping.IsValidIndex(MeshIndex) && ArmPose.IsValidIndex(ArmMapping[MeshIndex]))
                Output.Pose[I].SetRotation(ArmPose[ArmMapping[MeshIndex]].GetRotation());
        }
        const float TorsoPitch = AimPitch > 0.f ? AimPitch * .32f : AimPitch;
        if (bHasHandTargets)
        {
            const auto Right = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetReferenceSkeleton().FindBoneIndex(TEXT("hand_r"))));
            const auto Left = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetReferenceSkeleton().FindBoneIndex(TEXT("hand_l"))));
            if (Right != INDEX_NONE && Left != INDEX_NONE)
            {
                FCSPose<FCompactPose> CS;
                CS.InitPose(Output.Pose);
                FTransform RightTarget = CS.GetComponentSpaceTransform(Right);
                // Quantum mesh axes: +Y forward, -X right. Clear the vest without stretching the arms.
                RightTarget.AddToTranslation(FVector(-6.f, 12.f, -3.f));
                if (AimPitch > 0.f)
                {
                    const auto UpperArm = Output.Pose.GetParentBoneIndex(Output.Pose.GetParentBoneIndex(Right));
                    const FVector Pivot = CS.GetComponentSpaceTransform(UpperArm).GetLocation();
                    const FQuat Raise(FVector::ForwardVector, FMath::DegreesToRadians(AimPitch - TorsoPitch));
                    RightTarget.SetLocation(Pivot + Raise.RotateVector(RightTarget.GetLocation() - Pivot));
                    RightTarget.SetRotation(Raise * RightTarget.GetRotation());
                }
                const FTransform RightHand = FitArm(Output.Pose, CS, Right, RightTarget, -1.f);
                // Preserve the animated grip relation, including the left hand leaving the gun during reload.
                FitArm(Output.Pose, CS, Left, LeftHandToRight * RightHand, 1.f);
            }
        }
        const int32 SpineIndex = Bones.GetReferenceSkeleton().FindBoneIndex(TEXT("spine_03"));
        if (SpineIndex != INDEX_NONE)
        {
            const FCompactPoseBoneIndex Spine = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(SpineIndex));
            if (Spine != INDEX_NONE)
            {
                FQuat ParentRotation = FQuat::Identity;
                FCompactPoseBoneIndex Parent = Output.Pose.GetParentBoneIndex(Spine);
                while (Parent != INDEX_NONE)
                {
                    ParentRotation = Output.Pose[Parent].GetRotation() * ParentRotation;
                    Parent = Output.Pose.GetParentBoneIndex(Parent);
                }
                const FVector Axis = ParentRotation.Inverse().RotateVector(FVector::ForwardVector);
                Output.Pose[Spine].SetRotation(FQuat(Axis, FMath::DegreesToRadians(TorsoPitch)) * Output.Pose[Spine].GetRotation());
            }
        }
        Output.Pose.NormalizeRotations();
        return true;
    }
};

URifleBodyAnimInstance::URifleBodyAnimInstance()
{
    const TCHAR* Names[] = {TEXT("A_MM_Idle"), TEXT("A_MM_Walk_InPlace"), TEXT("A_MM_Run_Fwd"), TEXT("A_MM_Jump"), TEXT("A_MM_Fall_Loop"), TEXT("A_MM_Land")};
    for (const TCHAR* Name : Names)
    {
        ConstructorHelpers::FObjectFinder<UAnimSequence> Sequence(*(FString(TEXT("/Game/Assets/Characters/Quantum/Demo/Animations/")) + Name));
        MovementAnimations.Add(Sequence.Object);
    }
    for (const TCHAR* Direction : {TEXT("Fwd"),TEXT("Right"),TEXT("Bwd"),TEXT("Left")})
    {
        ConstructorHelpers::FObjectFinder<UAnimSequence> Clip(*(FString(TEXT("/Game/Templates/Mannequins/Anims/Rifle/Walk/MF_Rifle_Walk_")) + Direction));
        MovementAnimations.Add(Clip.Object);
    }
    for (const TCHAR* Name : {TEXT("Crouch_Idle_Rifle_Hip"), TEXT("Stand_to_Crouch_Rifle_Hip"),
        TEXT("Crouch_to_Stand_Rifle_Hip"), TEXT("Crouch_Walk_Fwd_Rifle_Hip"), TEXT("Crouch_Walk_Rt_Rifle_Hip"),
        TEXT("Crouch_Walk_Bwd_Rifle_Hip"), TEXT("Crouch_Walk_Lt_Rifle_Hip")})
    {
        ConstructorHelpers::FObjectFinder<UAnimSequence> Clip(*(FString(TEXT("/Game/Game/Characters/RifleCrouch/")) + Name));
        MovementAnimations.Add(Clip.Object);
    }
    bUseMultiThreadedAnimationUpdate = false;
}

FAnimInstanceProxy* URifleBodyAnimInstance::CreateAnimInstanceProxy() { return new FRifleBodyProxy(this); }
void URifleBodyAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) { delete Proxy; }
