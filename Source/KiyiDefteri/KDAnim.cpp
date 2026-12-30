#include "KDAnim.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/BlendSpace.h"
#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Actor.h"
#include "TwoBoneIK.h"
#include "UObject/ConstructorHelpers.h"

UKDAnimInstance::UKDAnimInstance()
{
	static ConstructorHelpers::FObjectFinder<UBlendSpace> M(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/BS_Idle_Walk_Run.BS_Idle_Walk_Run"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> J(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Jump.MM_Jump"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> F(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Fall_Loop.MM_Fall_Loop"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> L(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Land.MM_Land"));
	MoveSpace = M.Object; JumpAnim = J.Object; FallAnim = F.Object; LandAnim = L.Object;
}

float UKDAnimInstance::HandError() const
{
	const USkeletalMeshComponent* C = GetSkelMeshComponent();
	const UKDLookComponent* L = GetOwningActor() ? GetOwningActor()->FindComponentByClass<UKDLookComponent>() : nullptr;
	if (!C || !L || !L->Anim.bHands) { return 999.f; }
	return FMath::Max(FVector::Dist(C->GetSocketLocation(TEXT("hand_l")), L->Anim.HandL), FVector::Dist(C->GetSocketLocation(TEXT("hand_r")), L->Anim.HandR));
}

void FKDAnimProxy::Initialize(UAnimInstance* I)
{
	FAnimInstanceProxy::Initialize(I);
	const UKDAnimInstance* K = CastChecked<UKDAnimInstance>(I);
	Move.SetBlendSpace(K->MoveSpace); Move.SetLoop(true); Move.SetResetPlayTimeWhenBlendSpaceChanges(false);
	Jump.SetSequence(K->JumpAnim); Jump.SetLoopAnimation(false);
	Fall.SetSequence(K->FallAnim); Fall.SetLoopAnimation(true);
	Land.SetSequence(K->LandAnim); Land.SetLoopAnimation(false);
	FAnimationInitializeContext C(this);
	Move.Initialize_AnyThread(C); Jump.Initialize_AnyThread(C); Fall.Initialize_AnyThread(C); Land.Initialize_AnyThread(C);
}

void FKDAnimProxy::GetCustomNodes(TArray<FAnimNode_Base*>& Out) { Out.Append({ &Move, &Jump, &Fall, &Land }); }

void FKDAnimProxy::CacheBones()
{
	FAnimInstanceProxy::CacheBones();
	FAnimationCacheBonesContext C(this);
	Move.CacheBones_AnyThread(C); Jump.CacheBones_AnyThread(C); Fall.CacheBones_AnyThread(C); Land.CacheBones_AnyThread(C);
}

void FKDAnimProxy::PreUpdate(UAnimInstance* I, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(I, DeltaSeconds);
	const USkeletalMeshComponent* C = I->GetSkelMeshComponent();
	const UKDLookComponent* L = I->GetOwningActor() ? I->GetOwningActor()->FindComponentByClass<UKDLookComponent>() : nullptr;
	if (!C || !L) { return; }
	In = L->Anim;
	ToWorld = C->GetComponentTransform();

	if (Time == 0.f) { Time = In.Seed; }
	Time += DeltaSeconds;
	auto Go = [DeltaSeconds](float& V, float To, float Speed) { V = FMath::FInterpTo(V, To, DeltaSeconds, Speed); };
	if (In.bInAir && !bWasAir) { AirTime = 0.f; bJumpRestart = true; }
	if (!In.bInAir && bWasAir) { LandTime = AirTime > 0.35f ? 0.f : 1.f; bLandRestart = true; }
	bWasAir = In.bInAir;
	AirTime += DeltaSeconds; LandTime += DeltaSeconds;
	Go(Air, In.bInAir && !In.bLying ? 1.f : 0.f, 14.f);
	Go(Hands, In.bHands ? 1.f : 0.f, 12.f);
	Go(Look, In.bLookAt ? 1.f : 0.f, 5.f);
	Go(TalkA, In.Talk, 6.f);
	Go(WorkA, In.Work, 6.f);
	Go(SitA, In.Sit, 5.f);
	Go(EatA, In.Eat, 5.f);
	Go(PhoneA, In.Phone, 4.f);
	Go(UmbrellaA, In.Umbrella, 6.f);
	if (In.Umbrella > 0.f) { HandR = ToWorld.InverseTransformPosition(In.HandR); }
	if (In.bHands)
	{
		HandL = ToWorld.InverseTransformPosition(In.HandL);
		HandR = ToWorld.InverseTransformPosition(In.HandR);
	}
	// Alcaktaki yuke dizden inilir.
	const float Low = In.bHands ? FMath::Clamp(96.f - float(HandL.Z + HandR.Z) * 0.5f, 0.f, 48.f) : 0.f;
	Go(Drop, In.bLying ? 0.f : FMath::Max(Low, In.Crouch * 34.f), 14.f);

	Move.SetPosition(FVector(In.Direction, In.Speed, 0.f));
	// Yorgun oyuncu durup beklerken daha yavas nefes alir.
	Move.SetPlayRate((In.Speed < 10.f ? 1.f - 0.35f * In.Tired : 1.f) * (In.Seed > 0.f ? 0.94f + 0.12f * FMath::Frac(In.Seed) : 1.f));
}

void FKDAnimProxy::UpdateAnimationNode(const FAnimationUpdateContext& Context)
{
	if (bJumpRestart) { FAnimationInitializeContext C(this); Jump.Initialize_AnyThread(C); bJumpRestart = false; }
	if (bLandRestart) { FAnimationInitializeContext C(this); Land.Initialize_AnyThread(C); bLandRestart = false; }
	Move.Update_AnyThread(Context);
	if (Air > 0.01f) { Jump.Update_AnyThread(Context); Fall.Update_AnyThread(Context); }
	if (LandTime < 0.5f) { Land.Update_AnyThread(Context); }
}

namespace
{
	/** Yerel duruşu bilesen uzayinda duzenlemek icin kucuk yardimci. */
	struct FRig
	{
		FCompactPose& Pose;
		const FBoneContainer& Bones;
		explicit FRig(FCompactPose& P) : Pose(P), Bones(P.GetBoneContainer()) {}

		FCompactPoseBoneIndex Find(const TCHAR* Name) const
		{
			const int32 I = Bones.GetPoseBoneIndexForBoneName(FName(Name));
			return I == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(I));
		}
		FTransform Get(FCompactPoseBoneIndex B) const
		{
			FTransform T = FTransform::Identity;
			for (; B.IsValid(); B = Bones.GetParentBoneIndex(B)) { T = T * Pose[B]; }
			return T;
		}
		void Set(FCompactPoseBoneIndex B, const FTransform& CS)
		{
			Pose[B] = CS.GetRelativeTransform(Get(Bones.GetParentBoneIndex(B)));
			Pose[B].NormalizeRotation();
		}
		/** Kemigi bilesen eksenlerinde dondurur, cocuklari onu izler. */
		void Turn(const TCHAR* Name, const FQuat& Q)
		{
			const FCompactPoseBoneIndex B = Find(Name);
			if (!B.IsValid()) { return; }
			FTransform T = Get(B);
			T.SetRotation(Q * T.GetRotation());
			Set(B, T);
		}
		FTransform Ref(const TCHAR* Name) const
		{
			FTransform T = FTransform::Identity;
			for (FCompactPoseBoneIndex B = Find(Name); B.IsValid(); B = Bones.GetParentBoneIndex(B)) { T = T * Bones.GetRefPoseTransform(B); }
			return T;
		}
		void Limb(const TCHAR* A, const TCHAR* B, const TCHAR* C, const FVector& Target, const FVector& Pole, const FQuat& EndRot, float Alpha)
		{
			const FCompactPoseBoneIndex IA = Find(A), IB = Find(B), IC = Find(C);
			if (Alpha <= 0.001f || !IA.IsValid() || !IB.IsValid() || !IC.IsValid()) { return; }
			FTransform TA = Get(IA), TB = Get(IB), TC = Get(IC);
			const FVector Goal = FMath::Lerp(TC.GetLocation(), Target, Alpha);
			const FQuat Rot = FQuat::Slerp(TC.GetRotation(), EndRot, Alpha);
			AnimationCore::SolveTwoBoneIK(TA, TB, TC, FMath::Lerp(TB.GetLocation(), Pole, Alpha), Goal, false, 1.0, 1.0);
			TC.SetRotation(Rot);
			Set(IA, TA); Set(IB, TB); Set(IC, TC);
		}
		/** Avuc ve parmak yonunden el donusu. Side: sol +1, sag -1 (bilesen X'i). */
		FQuat Hand(float Side, const FVector& Fingers, const FVector& Palm) const
		{
			const TCHAR* H = Side > 0 ? TEXT("hand_l") : TEXT("hand_r");
			const TCHAR* M = Side > 0 ? TEXT("middle_01_l") : TEXT("middle_01_r");
			const FTransform RH = Ref(H);
			const FQuat From = FRotationMatrix::MakeFromXY(Ref(M).GetLocation() - RH.GetLocation(), FVector(-Side, 0, 0)).ToQuat();
			const FQuat To = FRotationMatrix::MakeFromXY(Fingers, Palm).ToQuat();
			return To * From.Inverse() * RH.GetRotation();
		}
	};
	FQuat RotX(float Deg) { return FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Deg)); }
	FQuat RotZ(float Deg) { return FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(Deg)); }
}

bool FKDAnimProxy::Evaluate(FPoseContext& Output)
{
	Move.Evaluate_AnyThread(Output);
	auto BlendIn = [&](FAnimNode_SequencePlayer_Standalone& Node, float W)
	{
		if (W <= 0.01f) { return; }
		FPoseContext Other(Output);
		Node.Evaluate_AnyThread(Other);
		FPoseContext Base(Output);
		Base.Pose.CopyBonesFrom(Output.Pose);
		Base.Curve.CopyFrom(Output.Curve);
		FAnimationPoseData A(Base), B(Other), R(Output);
		FAnimationRuntime::BlendTwoPosesTogether(A, B, 1.f - W, R);
	};
	BlendIn(Fall, Air);
	BlendIn(Jump, Air * FMath::Clamp(1.f - (AirTime - 0.3f) / 0.2f, 0.f, 1.f));
	if (LandTime < 0.5f) { BlendIn(Land, (1.f - LandTime / 0.5f) * 0.8f * (1.f - Air) * (In.Speed < 50.f ? 1.f : 0.4f)); }

	// Manken +Y'ye bakar, +X soludur. RotX(-) one egilme.
	FRig R(Output.Pose);
	const FCompactPoseBoneIndex Pelvis = R.Find(TEXT("pelvis"));
	if (!Pelvis.IsValid()) { return true; }

	if (In.bLying)
	{
		// Sirtustu, eller karinda. Govdeyi yataga karakter yatirir.
		const FTransform Rib = R.Get(R.Find(TEXT("spine_03")));
		const float Breath = FMath::Sin(Time * 1.4f) * 0.8f;
		for (float S : { 1.f, -1.f })
		{
			const FVector To = Rib.GetLocation() + FVector(S * 7.f, 17.f + Breath, -4.f);
			R.Limb(S > 0 ? TEXT("upperarm_l") : TEXT("upperarm_r"), S > 0 ? TEXT("lowerarm_l") : TEXT("lowerarm_r"), S > 0 ? TEXT("hand_l") : TEXT("hand_r"),
				To, To + FVector(S * 60.f, -10.f, -10.f), R.Hand(S, FVector(-S, 0.2f, -0.3f), FVector(0, -1, 0)), 1.f);
		}
		return true;
	}

	// --- Bacaklar: once ayaklarin olmasi gereken yer saklanir, sonra kalca iner.
	const float Ground = 1.f - Air;
	const FTransform FootL = R.Get(R.Find(TEXT("foot_l"))), FootR = R.Get(R.Find(TEXT("foot_r")));
	const FVector KneeL = R.Get(R.Find(TEXT("calf_l"))).GetLocation(), KneeR = R.Get(R.Find(TEXT("calf_r"))).GetLocation();
	const float Down = Drop * Ground - FMath::Min(0.f, FMath::Min(In.FootL, In.FootR)) * Ground;
	if (Down > 0.1f || FMath::Abs(In.FootL) > 0.1f || FMath::Abs(In.FootR) > 0.1f)
	{
		FTransform P = R.Get(Pelvis);
		P.AddToTranslation(FVector(0.f, -Drop * 0.35f, -Down));
		R.Set(Pelvis, P);
		R.Limb(TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l"), FootL.GetLocation() + FVector(0, 0, In.FootL * Ground), KneeL + FVector(6, 60, 0), FootL.GetRotation(), 1.f);
		R.Limb(TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r"), FootR.GetLocation() + FVector(0, 0, In.FootR * Ground), KneeR + FVector(-6, 60, 0), FootR.GetRotation(), 1.f);
	}

	// --- Oturma: kalca iskemle yuksekligine iner, ayaklar one basar.
	if (SitA > 0.01f)
	{
		FTransform P = R.Get(Pelvis);
		P.AddToTranslation(FVector(0.f, 0.f, -42.f * SitA));
		R.Set(Pelvis, P);
		for (float S : { 1.f, -1.f })
		{
			const FTransform& F = S > 0 ? FootL : FootR;
			const FVector To = FMath::Lerp(F.GetLocation(), FVector(S * 14.f, 40.f + 4.f * S, R.Ref(TEXT("foot_l")).GetLocation().Z), SitA);
			R.Limb(S > 0 ? TEXT("thigh_l") : TEXT("thigh_r"), S > 0 ? TEXT("calf_l") : TEXT("calf_r"), S > 0 ? TEXT("foot_l") : TEXT("foot_r"), To, To + FVector(S * 8.f, 40.f, 70.f), F.GetRotation(), 1.f);
		}
	}

	// --- Omurga: yorgunluk, yuk, egilme ve bakis. Yerinde donuste govde kalcadan once doner.
	const float Sway = FMath::Sin(Time * 0.9f) * 1.5f * In.Tired;
	const float Bend = 13.f * In.Tired + Drop * 0.75f + 5.f * WorkA + 7.f * EatA - 5.f * Hands * (1.f - Drop / 48.f) + FMath::Clamp(-In.Pitch, 0.f, 60.f) * 0.18f;
	for (const TCHAR* S : { TEXT("spine_01"), TEXT("spine_03"), TEXT("spine_05") }) { R.Turn(S, RotZ(In.TurnYaw / 3.f) * RotX(-Bend / 3.f + Sway * 0.3f)); }
	float HeadPitch = FMath::Clamp(In.Pitch, -60.f, 50.f) * 0.65f - 14.f * In.Tired + 22.f * In.Yawn - 14.f * WorkA - 20.f * PhoneA - 10.f * EatA + Bend * 0.5f;
	float HeadYaw = 0.f;
	const FVector Head = R.Get(R.Find(TEXT("head"))).GetLocation();
	if (Look > 0.01f)
	{
		const FVector D = ToWorld.InverseTransformPosition(In.LookAt) - Head;
		HeadYaw = Look * FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(-D.X, D.Y)), -65.f, 65.f);
		HeadPitch = FMath::Lerp(HeadPitch, FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(D.Z, D.Size2D())), -30.f, 30.f) + Bend * 0.6f, Look);
	}
	// Konusurken kucuk bas hareketi.
	HeadPitch += TalkA * FMath::Sin(Time * 4.3f) * 3.f;
	const FQuat HalfHead = RotZ(HeadYaw * 0.5f) * RotX(HeadPitch * 0.5f);
	R.Turn(TEXT("neck_01"), HalfHead);
	R.Turn(TEXT("head"), HalfHead);

	// --- Kollar
	const FVector HeadNow = R.Get(R.Find(TEXT("head"))).GetLocation();
	auto Arm = [&](float S, const FVector& To, const FVector& Fingers, const FVector& Palm, float A)
	{
		const FVector Pole = To + FVector(S * 45.f, -50.f, -45.f);
		R.Limb(S > 0 ? TEXT("upperarm_l") : TEXT("upperarm_r"), S > 0 ? TEXT("lowerarm_l") : TEXT("lowerarm_r"), S > 0 ? TEXT("hand_l") : TEXT("hand_r"), To, Pole, R.Hand(S, Fingers, Palm), A);
	};
	if (Hands > 0.01f)
	{
		Arm(1.f, HandL, FVector(-0.15f, 1.f, -0.25f), FVector(-1, 0, 0), Hands);
		Arm(-1.f, HandR, FVector(0.15f, 1.f, -0.25f), FVector(1, 0, 0), Hands);
	}
	if (UmbrellaA > 0.01f) { Arm(-1.f, HandR, FVector(0.1f, 0.9f, 0.4f), FVector(1, 0, 0), UmbrellaA * (1.f - Hands)); }
	const float Free = 1.f - FMath::Max(Hands, UmbrellaA);
	if (PhoneA > 0.01f)
	{
		const FVector C = R.Get(R.Find(TEXT("spine_04"))).GetLocation();
		Arm(-1.f, C + FVector(-7.f, 30.f, 3.f + 0.6f * FMath::Sin(Time * 5.f)), FVector(0.3f, 0.5f, 0.8f), FVector(0, -1, 0.3f), PhoneA * Free);
	}
	if (EatA > 0.01f)
	{
		// Kasik tabaktan agza: alti saniyelik dongunun yarisinda.
		const FVector C = R.Get(R.Find(TEXT("spine_03"))).GetLocation();
		const float Up = FMath::Square(FMath::Max(0.f, FMath::Sin(Time * 1.7f)));
		Arm(-1.f, FMath::Lerp(C + FVector(-14.f, 34.f, -6.f), HeadNow + FVector(-3.f, 17.f, 2.f), Up), FVector(0.6f, 0.6f, 0.2f), FVector(0, -0.3f, -1.f), EatA * Free);
		Arm(1.f, C + FVector(16.f, 34.f, -8.f), FVector(-0.5f, 1.f, 0.f), FVector(0, 0, -1), EatA * (1.f - Hands));
	}
	if (In.Yawn > 0.01f) { Arm(-1.f, HeadNow + FVector(-1.f, 15.f, 2.f), FVector(0.8f, 0.1f, 0.6f), FVector(0, -1, 0), FMath::Min(1.f, In.Yawn * 1.6f) * Free); }
	if (In.Shield > 0.01f) { Arm(-1.f, HeadNow + FVector(-9.f, 14.f, 14.f), FVector(1.f, 0.25f, 0.f), FVector(0, 0, -1), FMath::Min(1.f, In.Shield * 1.6f) * Free); }
	if (WorkA > 0.01f)
	{
		// Tezgah: sol el tutar, sag el yazar.
		const FVector C = R.Get(R.Find(TEXT("spine_03"))).GetLocation();
		Arm(1.f, C + FVector(15.f, 36.f, -4.f), FVector(-0.4f, 1.f, 0.f), FVector(0, 0, -1), WorkA * Free);
		Arm(-1.f, C + FVector(-12.f + 5.f * FMath::Sin(Time * 2.2f), 38.f, -3.f + FMath::Sin(Time * 11.f)), FVector(0.3f, 1.f, -0.3f), FVector(0.4f, 0, -1), WorkA * Free);
	}
	if (TalkA > 0.01f)
	{
		const FVector C = R.Get(R.Find(TEXT("spine_04"))).GetLocation();
		const float Beat = FMath::Max(0.f, FMath::Sin(Time * 1.9f));
		Arm(-1.f, C + FVector(-22.f, 30.f + 6.f * Beat, -14.f + 14.f * Beat), FVector(-0.2f, 1.f, 0.35f), FVector(0.5f, 0, 0.9f), TalkA * Free * (0.35f + 0.6f * Beat));
	}
	return true;
}
