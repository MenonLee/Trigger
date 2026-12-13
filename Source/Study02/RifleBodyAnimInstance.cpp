// [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
#include "RifleBodyAnimInstance.h"
#include "RifleViewCharacter.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "TwoBoneIK.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr int32 DirectionCount = 8;
    constexpr int32 WalkStart = 6;
    constexpr int32 JogStart = WalkStart + DirectionCount;
    constexpr int32 CrouchStart = JogStart + DirectionCount;

    constexpr int32 HoldStart = CrouchStart + 7;

    struct FGaitCycle
    {
        float StrideCm;
        int32 CyclesInClip;
        float LeftToeOff; // Normalized clip time when the left foot starts its swing.
    };

    // Measured from the root-relative motion of the supporting toe. Ordered clockwise from forward.
    constexpr FGaitCycle WalkCycles[] = {
        {226,2,.175f}, {226,2,.175f}, {220,2,.433f}, {165,2,.075f},
        {175,2,.071f}, {165,2,.075f}, {179,2,.192f}, {226,2,.175f}};
    constexpr FGaitCycle JogCycles[] = {
        {296,3,.263f}, {291,3,.263f}, {293,2,.100f}, {207,4,.221f},
        {209,4,.221f}, {207,4,.221f}, {259,1,.875f}, {291,3,.263f}};
}

struct FRifleBodyProxy : FAnimInstanceProxy
{
    using FAnimInstanceProxy::FAnimInstanceProxy;
    TArray<UAnimSequence*> Animations;
    TArray<FTransform> ArmPose;
    TArray<int32> ArmMapping;
    TArray<FTransform> HipHold, AimHold;
    TWeakObjectPtr<USkeletalMesh> HoldMesh;
    bool bHoldPad = false;
    FTransform PadInBody;
    float LiveArmWeight = 0;
    FTransform LeftHandToRight;
    bool bHasHandTargets = false;
    float Clock = 0, AirTime = 0, LandTime = 1, Speed = 0, AirWeight = 0, AimPitch = 0;
    bool bInAir = false, bCrouched = false;
    float CrouchProgress = 0;
    float CrouchWalkWeight = 0;
    float AimWeight = 0, WalkPhase = 0;
    float GroundCycles = 0, JogWeight = 0;
    float GaitWeights[DirectionCount] = {1.f};
    float SprintWeight = 0, SprintTime = 0;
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
        const float CrouchWalkTarget = bCrouched ? FMath::SmoothStep(5.f, 150.f, Speed) : 0.f;
        CrouchWalkWeight = FMath::Lerp(CrouchWalkWeight, CrouchWalkTarget,
            1.f - FMath::Exp(-(CrouchWalkTarget > CrouchWalkWeight ? 11.f : 9.f) * Dt));
        AimWeight = FMath::FInterpTo(AimWeight, Character->bAiming ? 1.f : 0.f, Dt, 12.f);
        const FVector LocalVelocity = Character->GetActorRotation().UnrotateVector(Character->GetVelocity());
        if (Speed > 10.f)
            Travel = FMath::Vector2DInterpTo(Travel,FVector2D(LocalVelocity.X,LocalVelocity.Y)/Speed,Dt,10.f);
        const float Sector = FRotator::ClampAxis(FMath::RadiansToDegrees(FMath::Atan2(LocalVelocity.Y, LocalVelocity.X))) / 45.f;
        const int32 First = FMath::FloorToInt(Sector) % DirectionCount;
        const float Fraction = FMath::Frac(Sector);
        const float Response = Speed > 10.f ? 1.f - FMath::Exp(-12.f * Dt) : 0.f;
        float WalkStride = 0.f, JogStride = 0.f;
        // Crossfade the actual clips on a reversal without sweeping through unrelated directions.
        for (int32 I = 0; I < DirectionCount; ++I)
        {
            const float Target = I == First ? 1.f - Fraction : I == (First + 1) % DirectionCount ? Fraction : 0.f;
            GaitWeights[I] = FMath::Lerp(GaitWeights[I], Target, Response);
            WalkStride += GaitWeights[I] * WalkCycles[I].StrideCm;
            JogStride += GaitWeights[I] * JogCycles[I].StrideCm;
        }
        const bool bFalling = Character->GetCharacterMovement()->IsFalling();
        const float ForwardFraction = Speed > 1.f ? float(LocalVelocity.X) / Speed : 0.f;
        const float SprintTarget = Character->bSprinting && !Character->bAiming && !bCrouched && !bFalling
            ? FMath::SmoothStep(.25f, .66f, ForwardFraction) * FMath::SmoothStep(200.f, 650.f, Speed) : 0.f;
        SprintWeight = FMath::Lerp(SprintWeight, SprintTarget, 1.f - FMath::Exp(-8.f * Dt));
        SprintTime = SprintWeight > KINDA_SMALL_NUMBER ? SprintTime + Dt * Speed / 960.f : 0.f;
        JogWeight = FMath::SmoothStep(300.f, 480.f, Speed) * (1.f - AimWeight);
        // Twelve strides wrap all clips (one, two, three or four strides) without changing their phase.
        GroundCycles = FMath::Fmod(GroundCycles + Dt * Speed / FMath::Lerp(WalkStride, JogStride, JogWeight), 12.f);
        WalkPhase = FMath::Fmod(WalkPhase + Dt * Speed / 400.f, 1.f);
        if (bFalling && !bInAir) AirTime = 0;
        if (!bFalling && bInAir) LandTime = 0;
        bInAir = bFalling;
        Clock += Dt; AirTime += Dt; LandTime += Dt;
        AimPitch = FMath::Clamp(FRotator::NormalizeAxis(Character->GetBaseAimRotation().Pitch), -65.f, 65.f);
        AirWeight = FMath::FInterpTo(AirWeight, bInAir ? 1.f : 0.f, Dt, 14.f);
        auto* Arms = Character->FirstPersonHands.Get();
        auto* Body = Character->GetMesh();
        if (!Arms || !Arms->GetSkeletalMeshAsset() || !Body->GetSkeletalMeshAsset()) return;
        bHoldPad = Character->IsHoldingDronePad();
        if (bHoldPad)
        {
            PadInBody = Character->DataPad->GetComponentTransform().GetRelativeTransform(Body->GetComponentTransform());
        }
        ArmPose = Arms->GetBoneSpaceTransforms();
        const auto& SourceRef = Arms->GetSkeletalMeshAsset()->GetRefSkeleton();
        if (HoldMesh.Get() != Arms->GetSkeletalMeshAsset())
        {
            HoldMesh = Arms->GetSkeletalMeshAsset();
            auto CacheHold = [&](UAnimSequence* Sequence, TArray<FTransform>& Pose)
            {
                Pose = SourceRef.GetRefBonePose();
                if (!Sequence) { Pose.Reset(); return; }
                const auto& Skeleton = Sequence->GetSkeleton()->GetReferenceSkeleton();
                for (int32 I = 0; I < Pose.Num(); ++I)
                {
                    const int32 Track = Skeleton.FindBoneIndex(SourceRef.GetBoneName(I));
                    if (Track != INDEX_NONE)
                        Sequence->GetBoneTransform(Pose[I], FSkeletonPoseBoneIndex(Track), FAnimExtractContext(0.0, false), false);
                }
            };
            CacheHold(Animations[HoldStart], HipHold);
            CacheHold(Animations[HoldStart+1], AimHold);
            ArmMapping.Reset();
        }
        // Movement loops on the first-person arms must not shake the third-person rifle.
        const bool bWeaponAction = Character->bReloading || (Arms->GetAnimInstance() && Arms->GetAnimInstance()->GetCurrentActiveMontage());
        LiveArmWeight = bWeaponAction ? 1.f : FMath::Max(AirWeight, LiveArmWeight - Dt * 10.f);
        if (LiveArmWeight < 1.f && HipHold.Num() == ArmPose.Num() && AimHold.Num() == ArmPose.Num())
        {
            for (int32 I = 0; I < ArmPose.Num(); ++I)
            {
                FTransform Hold;
                Hold.Blend(HipHold[I], AimHold[I], FMath::Max(AimWeight, SprintWeight));
                ArmPose[I].BlendWith(Hold, 1.f - LiveArmWeight);
            }
        }
        const int32 Left = Arms->GetBoneIndex(TEXT("hand_l")), Right = Arms->GetBoneIndex(TEXT("hand_r"));
        bHasHandTargets = ArmPose.IsValidIndex(Left) && ArmPose.IsValidIndex(Right);
        if (bHasHandTargets)
            LeftHandToRight = FAnimationRuntime::GetComponentSpaceTransform(SourceRef, ArmPose, Left).GetRelativeTransform(
                FAnimationRuntime::GetComponentSpaceTransform(SourceRef, ArmPose, Right));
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

    void SampleGroundGait(FPoseContext& Pose, int32 Start, const FGaitCycle* Cycles)
    {
        auto SampleDirection = [&](FPoseContext& Target, int32 Direction)
        {
            const int32 Index = Start + Direction;
            const FGaitCycle& Cycle = Cycles[Direction];
            const float Phase = GroundCycles / Cycle.CyclesInClip + Cycle.LeftToeOff;
            Sample(Target, Index, Animations[Index] ? Phase * Animations[Index]->GetPlayLength() : 0.f);
        };
        float Total = 0.f;
        for (int32 I = 0; I < DirectionCount; ++I)
        {
            const float Weight = GaitWeights[I];
            if (Weight < .005f) continue;
            if (Total == 0.f) SampleDirection(Pose, I);
            else
            {
                FPoseContext Other(this);
                SampleDirection(Other, I);
                Blend(Pose, Other, Weight / (Total + Weight));
            }
            Total += Weight;
        }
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

    void GripPad(FCompactPose& Pose, FCompactPoseBoneIndex Hand, bool bRight)
    {
        // Pad mesh axes: X down the display, Y out of the glass, Z across to the right.
        const float Side = bRight ? 1.f : -1.f;
        const float FingerAxis = -Side; // The Quantum skeleton mirrors the hand bones.
        const FVector KnuckleDirection(-.45f, -.80f, .40f * Side);
        const FQuat WristRotation = PadInBody.GetRotation() * FRotationMatrix::MakeFromXZ(
            KnuckleDirection * FingerAxis, FVector(-Side, 0, 0)).ToQuat();
        const FVector MiddleKnuckle = PadInBody.TransformPosition(FVector(10, -8, 100 * Side));
        const FVector Wrist = MiddleKnuckle - WristRotation.RotateVector(FVector(9.45f * FingerAxis, 0, 0));
        FCSPose<FCompactPose> Arm;
        Arm.InitPose(Pose);
        FitArm(Pose, Arm, Hand, FTransform(WristRotation, Wrist), -Side);

        FCSPose<FCompactPose> Fingers;
        Fingers.InitPose(Pose);
        const FBoneContainer& Bones = Pose.GetBoneContainer();
        // The thumb rests on the front bezel; the other fingers curl around the outer rail.
        static const FName Roots[2][5] = {
            {TEXT("thumb_01_l"),TEXT("index_01_l"),TEXT("middle_01_l"),TEXT("ring_01_l"),TEXT("pinky_01_l")},
            {TEXT("thumb_01_r"),TEXT("index_01_r"),TEXT("middle_01_r"),TEXT("ring_01_r"),TEXT("pinky_01_r")}
        };
        for (int32 Digit=0; Digit<5; ++Digit)
        {
            int32 MeshIndex = Bones.GetReferenceSkeleton().FindBoneIndex(Roots[bRight][Digit]);
            if (MeshIndex == INDEX_NONE) continue;
            for (int32 Joint=0; Joint<3; ++Joint)
            {
                // Each imported phalanx chain is contiguous in the reference skeleton.
                const auto Bone = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex + Joint));
                if (Bone == INDEX_NONE) break;
                const auto Parent = Pose.GetParentBoneIndex(Bone);
                const FTransform ParentCS = Fingers.GetComponentSpaceTransform(Parent);
                FTransform Phalanx = Pose[Bone] * ParentCS;
                FVector Direction;
                if (Digit==0)
                {
                    static const FVector ThumbArc[] = {{-.85f,-.48f,.20f},{-.94f,-.25f,-.18f},{-.90f,-.04f,-.36f}};
                    const FVector Axis = ThumbArc[Joint];
                    Direction = PadInBody.TransformVectorNoScale(FVector(Axis.X,Axis.Y,Axis.Z*Side)).GetSafeNormal();
                }
                else
                {
                    const float Curl[] = {-.42f, -.06f, .32f};
                    Direction = PadInBody.TransformVectorNoScale(FVector(-.12f, Curl[Joint], -Side)).GetSafeNormal();
                }
                const FVector Along = Phalanx.GetRotation().GetAxisX() * FingerAxis;
                Phalanx.SetRotation(FQuat::FindBetweenNormals(Along,Direction) * Phalanx.GetRotation());
                Pose[Bone].SetRotation(ParentCS.GetRotation().Inverse() * Phalanx.GetRotation());
                Fingers.SetComponentSpaceTransform(Bone,Phalanx);
            }
        }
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
        FPoseContext Air(this), Fall(this), Land(this);
        Sample(Output, 0, 0.f);
        const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
        const auto LowerSpine = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetReferenceSkeleton().FindBoneIndex(TEXT("spine_01"))));
        FQuat TorsoRotation = FQuat::Identity;
        if (LowerSpine != INDEX_NONE)
        {
            FCSPose<FCompactPose> Idle;
            Idle.InitPose(Output.Pose);
            TorsoRotation = Idle.GetComponentSpaceTransform(LowerSpine).GetRotation();
        }
        if (Speed > 1.f && CrouchProgress < 1.f)
        {
            FPoseContext Legs(this);
            if (JogWeight >= 1.f) SampleGroundGait(Legs, JogStart, JogCycles);
            else SampleGroundGait(Legs, WalkStart, WalkCycles);
            if (JogWeight > 0.f && JogWeight < 1.f)
            {
                FPoseContext Jog(this);
                SampleGroundGait(Jog, JogStart, JogCycles);
                Blend(Legs, Jog, JogWeight);
            }
            if (Speed < 80.f) Blend(Legs, Output, 1.f - Speed / 80.f);
            // Imported strafes carry lateral travel on the pelvis as well as the root.
            // Keep the weight shift local to the capsule when reversing through idle.
            const auto Pelvis = LowerSpine != INDEX_NONE ? Output.Pose.GetParentBoneIndex(LowerSpine) : FCompactPoseBoneIndex(INDEX_NONE);
            if (Pelvis != INDEX_NONE)
            {
                const FVector IdleHip = Output.Pose[Pelvis].GetTranslation();
                const FVector Shift = Legs.Pose[Pelvis].GetTranslation() - IdleHip;
                Legs.Pose[Pelvis].SetTranslation(IdleHip + Shift.GetClampedToMaxSize(4.0));
            }
            CopyLegs(Output, Legs);
        }
        if (CrouchProgress > 0.f)
        {
            FPoseContext Low(this);
            if (CrouchProgress < 1.f)
            {
                const int32 Transition = CrouchStart + (bCrouched ? 1 : 2);
                Sample(Low,Transition,(bCrouched ? CrouchProgress : 1.f-CrouchProgress)*Animations[Transition]->GetPlayLength(),false);
            }
            else
            {
                Sample(Low,CrouchStart,Clock);
            }
            const float StepWeight = CrouchWalkWeight * FMath::SmoothStep(.55f, 1.f, CrouchProgress);
            if (StepWeight > .001f)
            {
                const float Sector = FRotator::ClampAxis(FMath::RadiansToDegrees(FMath::Atan2(Travel.Y,Travel.X))) / 90.f;
                const int32 Dir = FMath::FloorToInt(Sector)%4;
                const int32 A = CrouchStart + 3 + Dir, B = CrouchStart + 3 + (Dir+1)%4;
                FPoseContext Step(this), Other(this);
                Sample(Step,A,WalkPhase*Animations[A]->GetPlayLength());
                Sample(Other,B,WalkPhase*Animations[B]->GetPlayLength());
                Blend(Step,Other,FMath::Frac(Sector));
                Blend(Low,Step,StepWeight);
            }
            CopyLegs(Output,Low);
        }
        // Let the stride carry the shoulders while keeping the sight picture steadier when aiming.
        if (LowerSpine != INDEX_NONE)
        {
            FCSPose<FCompactPose> Gait;
            Gait.InitPose(Output.Pose);
            const float StrideFollow = FMath::Lerp(FMath::Lerp(.28f, .40f, JogWeight), .14f, AimWeight)
                * FMath::SmoothStep(0.f, 80.f, Speed);
            TorsoRotation = FQuat::Slerp(TorsoRotation, Gait.GetComponentSpaceTransform(LowerSpine).GetRotation(), StrideFollow);
            // Mesh faces +Y. Shift weight onto the travelling side.
            const float SideLean = Travel.Y * FMath::SmoothStep(0.f, 450.f, Speed) * (1.f - AimWeight) * (1.f - CrouchProgress);
            TorsoRotation = FQuat(FVector::RightVector, FMath::DegreesToRadians(-3.f * SideLean)) * TorsoRotation;
            // Rotate at the pelvis joint without translating the spine away from its parent.
            const FQuat PelvisRotation = Gait.GetComponentSpaceTransform(Output.Pose.GetParentBoneIndex(LowerSpine)).GetRotation();
            Output.Pose[LowerSpine].SetRotation(PelvisRotation.Inverse() * TorsoRotation);
        }
        if (SprintWeight > KINDA_SMALL_NUMBER && Animations.IsValidIndex(2) && Animations[2])
        {
            FPoseContext Run(this);
            Sample(Run, 2, SprintTime);
            if (LowerSpine != INDEX_NONE)
            {
                const auto Pelvis = Run.Pose.GetParentBoneIndex(LowerSpine);
                if (Pelvis != INDEX_NONE)
                {
                    FCSPose<FCompactPose> RunCS;
                    RunCS.InitPose(Run.Pose);
                    const FQuat PelvisRotation = RunCS.GetComponentSpaceTransform(Pelvis).GetRotation();
                    const float Angle = FMath::Clamp(FMath::Atan2(Travel.Y, Travel.X), -PI / 4., PI / 4.);
                    // Turn the stride into the travel direction while the rifle stays on the view heading.
                    const FQuat LocalTurn(PelvisRotation.UnrotateVector(FVector::UpVector), Angle);
                    Run.Pose[Pelvis].SetRotation(Run.Pose[Pelvis].GetRotation() * LocalTurn);
                    Run.Pose[LowerSpine].SetRotation(LocalTurn.Inverse() * Run.Pose[LowerSpine].GetRotation());
                }
            }
            Blend(Output, Run, SprintWeight);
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
        // Keep the target's limb lengths while reusing the rifle's animated arm rotations.
        for (FCompactPoseBoneIndex I : Output.Pose.ForEachBoneIndex())
        {
            const int32 MeshIndex = Bones.MakeMeshPoseIndex(I).GetInt();
            if (!bHoldPad && ArmMapping.IsValidIndex(MeshIndex) && ArmPose.IsValidIndex(ArmMapping[MeshIndex]))
                Output.Pose[I].SetRotation(ArmPose[ArmMapping[MeshIndex]].GetRotation());
        }
        const float TorsoPitch = bHoldPad ? 0.f : (AimPitch > 0.f ? AimPitch * .32f : AimPitch);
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
                if (bHoldPad)
                {
                    GripPad(Output.Pose,Right,true);
                    GripPad(Output.Pose,Left,false);
                }
                else
                {
                    const FTransform RightHand = FitArm(Output.Pose, CS, Right, RightTarget, -1.f);
                    // Preserve the animated grip relation, including the left hand leaving the gun during reload.
                    FitArm(Output.Pose, CS, Left, LeftHandToRight * RightHand, 1.f);
                }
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
    for (const TCHAR* Gait : {TEXT("Walk"), TEXT("Jog")})
    {
        for (const TCHAR* Direction : {TEXT("Fwd"), TEXT("Fwd_Right"), TEXT("Right"), TEXT("Bwd_Right"),
            TEXT("Bwd"), TEXT("Bwd_Left"), TEXT("Left"), TEXT("Fwd_Left")})
        {
            const FString Path = FString::Printf(TEXT("/Game/Templates/Mannequins/Anims/Rifle/%s/MF_Rifle_%s_%s"), Gait, Gait, Direction);
            ConstructorHelpers::FObjectFinder<UAnimSequence> Clip(*Path);
            MovementAnimations.Add(Clip.Object);
        }
    }
    for (const TCHAR* Name : {TEXT("Crouch_Idle_Rifle_Hip"), TEXT("Stand_to_Crouch_Rifle_Hip"),
        TEXT("Crouch_to_Stand_Rifle_Hip"), TEXT("Crouch_Walk_Fwd_Rifle_Hip"), TEXT("Crouch_Walk_Rt_Rifle_Hip"),
        TEXT("Crouch_Walk_Bwd_Rifle_Hip"), TEXT("Crouch_Walk_Lt_Rifle_Hip")})
    {
        ConstructorHelpers::FObjectFinder<UAnimSequence> Clip(*(FString(TEXT("/Game/Game/Characters/RifleCrouch/")) + Name));
        MovementAnimations.Add(Clip.Object);
    }
    for (const TCHAR* Name : {TEXT("AS_Rifle_Idle_Pose"), TEXT("AS_Rifle_ADS_Pose")})
    {
        ConstructorHelpers::FObjectFinder<UAnimSequence> Pose(*(FString(TEXT("/Game/Assets/Weapons/Rifle/Animations/")) + Name));
        MovementAnimations.Add(Pose.Object);
    }
    bUseMultiThreadedAnimationUpdate = false;
}

FAnimInstanceProxy* URifleBodyAnimInstance::CreateAnimInstanceProxy() { return new FRifleBodyProxy(this); }
void URifleBodyAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) { delete Proxy; }
// [AI] 끝
