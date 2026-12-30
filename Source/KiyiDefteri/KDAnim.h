#pragma once
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNode_SequencePlayer.h"
#include "AnimNodes/AnimNode_BlendSpacePlayer.h"
#include "KDLook.h"
#include "KDAnim.generated.h"

/** Is parcaciginda calisan bolum. Hazir yurume karisimi + kodla yapilan katmanlar:
 *  comelme ve ayak yerlestirme, omurga (yorgunluk, bakis), kollar (yuk, esneme, siper, konusma, tezgah). */
USTRUCT()
struct FKDAnimProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()
	FKDAnimProxy() = default;
	FKDAnimProxy(UAnimInstance* I) : FAnimInstanceProxy(I) {}

	virtual void Initialize(UAnimInstance* I) override;
	virtual void PreUpdate(UAnimInstance* I, float DeltaSeconds) override;
	virtual void UpdateAnimationNode(const FAnimationUpdateContext& Context) override;
	virtual bool Evaluate(FPoseContext& Output) override;
	virtual void CacheBones() override;
	virtual void GetCustomNodes(TArray<FAnimNode_Base*>& Out) override;

	FAnimNode_BlendSpacePlayer_Standalone Move;
	FAnimNode_SequencePlayer_Standalone Jump, Fall, Land;

	FKDAnimInput In;
	FTransform ToWorld;
	float Time = 0.f, Air = 0.f, AirTime = 0.f, LandTime = 1.f, Hands = 0.f, Drop = 0.f, Look = 0.f, TalkA = 0.f, WorkA = 0.f, SitA = 0.f, EatA = 0.f, PhoneA = 0.f, UmbrellaA = 0.f;
	FVector HandL = FVector::ZeroVector, HandR = FVector::ZeroVector;
	bool bWasAir = false, bJumpRestart = false, bLandRestart = false;
};

UCLASS(Transient)
class UKDAnimInstance : public UAnimInstance
{
	GENERATED_BODY()
public:
	UKDAnimInstance();
	UPROPERTY() TObjectPtr<UBlendSpace> MoveSpace;
	UPROPERTY() TObjectPtr<UAnimSequence> JumpAnim;
	UPROPERTY() TObjectPtr<UAnimSequence> FallAnim;
	UPROPERTY() TObjectPtr<UAnimSequence> LandAnim;
	/** Testin okudugu sonuc: ellerin tutma noktasina uzakligi, cm. */
	float HandError() const;
protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FKDAnimProxy(this); }
};
