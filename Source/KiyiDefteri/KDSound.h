#pragma once
#include "KDModels.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

/** Kisa dunya sesi: Radius santimetrede duyulmaz olur. Her makine kendi calar, agdan gitmez. */
inline void KDSoundAt(const UObject* Ctx, const TCHAR* Name, const FVector& At, float Volume = 1.f, float Radius = 1800.f)
{
	UWorld* W = Ctx ? Ctx->GetWorld() : nullptr;
	if (!W || W->GetNetMode() == NM_DedicatedServer || W->GetTimeSeconds() < 2.f) { return; }
	const APlayerController* PC = W->GetFirstPlayerController();
	if (!PC || !PC->PlayerCameraManager) { return; }
	const float D = float(FVector::Dist(PC->PlayerCameraManager->GetCameraLocation(), At));
	if (D > Radius) { return; }
	if (USoundBase* S = KDSound(Name)) { UGameplayStatics::PlaySoundAtLocation(W, S, At, Volume * FMath::Square(1.f - D / Radius), FMath::FRandRange(0.93f, 1.07f)); }
}

inline UAudioComponent* KDSoundLoop(AActor* Owner, USceneComponent* At, const TCHAR* Name, float Radius)
{
	USoundBase* S = KDSound(Name);
	if (!S) { return nullptr; }
	UAudioComponent* A = NewObject<UAudioComponent>(Owner);
	A->SetSound(S);
	A->bAutoActivate = false;
	A->bOverrideAttenuation = true;
	A->AttenuationOverrides.bAttenuate = true;
	A->AttenuationOverrides.AttenuationShapeExtents = FVector(200.f);
	A->AttenuationOverrides.FalloffDistance = Radius;
	A->SetupAttachment(At);
	A->RegisterComponent();
	return A;
}

/** Her adimda bir ses. Zemin malzemesine gore tas ya da ahsap. */
inline void KDFootstep(const ACharacter& C, float& Left, float Moved)
{
	if (Moved < 0.2f || !C.GetCharacterMovement()->IsMovingOnGround()) { Left = 40.f; return; }
	if ((Left -= Moved) > 0.f) { return; }
	const float Speed = float(C.GetVelocity().Size2D());
	Left = Speed > 380.f ? 125.f : 78.f;
	const APlayerController* PC = C.GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->PlayerCameraManager || FVector::DistSquared(PC->PlayerCameraManager->GetCameraLocation(), C.GetActorLocation()) > FMath::Square(1400.f)) { return; }
	const FVector Foot = C.GetActorLocation() - FVector(0, 0, 88);
	const UPrimitiveComponent* Floor = C.GetCharacterMovement()->CurrentFloor.HitResult.GetComponent();
	const UMaterialInterface* M = Floor ? Floor->GetMaterial(0) : nullptr;
	const bool bWood = M && M->GetName().Contains(TEXT("Ahsap"));
	static const TCHAR* Names[2][2] = { { TEXT("S_AdimTas1"), TEXT("S_AdimTas2") }, { TEXT("S_AdimAhsap1"), TEXT("S_AdimAhsap2") } };
	KDSoundAt(&C, Names[bWood][FMath::RandRange(0, 1)], Foot, (Speed > 380.f ? 0.8f : 0.5f) * (C.IsLocallyControlled() ? 0.7f : 1.f), 1400.f);
}
