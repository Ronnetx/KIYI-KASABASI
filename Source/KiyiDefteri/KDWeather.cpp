#include "KDWeather.h"
#include "KDGameState.h"
#include "KDModels.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "Misc/App.h"

namespace { constexpr int32 MaxDrops = 900; constexpr float Radius = 900.f; }

AKDWeather::AKDWeather()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	auto Make = [this](const TCHAR* Name)
	{
		UInstancedStaticMeshComponent* C = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		C->SetupAttachment(RootComponent);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->bAffectDistanceFieldLighting = false;
		C->bAffectDynamicIndirectLighting = false;
		return C;
	};
	Rain = Make(TEXT("Rain"));
	Rings = Make(TEXT("Rings"));
}

void AKDWeather::BeginPlay()
{
	Super::BeginPlay();
	World = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Materials/MPC_Dunya.MPC_Dunya"));
	if (!FApp::CanEverRender()) { SetActorTickEnabled(false); return; }
	Rain->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Rings->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
	for (UInstancedStaticMeshComponent* C : { Rain.Get(), Rings.Get() }) { C->SetMaterial(0, KDMaterial(TEXT("M_Yagmur"))); }
}

void AKDWeather::Respawn(FDrop& D, const FVector& Eye, bool bAnyHeight) const
{
	const float A = FMath::FRand() * 2.f * PI, R = Radius * FMath::Sqrt(FMath::FRand());
	D.At = Eye + FVector(FMath::Cos(A) * R, FMath::Sin(A) * R, bAnyHeight ? FMath::FRandRange(-150.f, 700.f) : 700.f);
	// Kameranin hemen onune damla koyma: goruntu surekli kapanmasin.
	if (R < 70.f) { D.At.X += 90.f; }
	FHitResult Hit;
	const FVector Top(D.At.X, D.At.Y, Eye.Z + 5000.f);
	D.Floor = GetWorld()->LineTraceSingleByChannel(Hit, Top, Top - FVector(0, 0, 9000), ECC_Visibility) ? float(Hit.Location.Z) : -160.f;
	D.Splash = 0.f;
}

void AKDWeather::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!GS || !PC) { return; }
	if (World) { UKismetMaterialLibrary::SetScalarParameterValue(this, World, TEXT("Islaklik"), GS->GetGroundWet()); }

	const int32 Want = FMath::RoundToInt(MaxDrops * FMath::Clamp(GS->GetRain(), 0.f, 1.f));
	FVector Eye; FRotator Rot;
	PC->GetPlayerViewPoint(Eye, Rot);
	if (Drops.Num() != Want)
	{
		const int32 Old = Drops.Num();
		Drops.SetNum(Want);
		for (int32 i = Old; i < Want; ++i) { Respawn(Drops[i], Eye, true); }
		Rain->ClearInstances(); Rings->ClearInstances();
		TArray<FTransform> Empty;
		Empty.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), Want);
		Rain->AddInstances(Empty, false, true); Rings->AddInstances(Empty, false, true);
	}
	if (Want == 0) { return; }

	const FVector Fall(60.f, 25.f, -900.f);
	const FQuat Tilt = FRotationMatrix::MakeFromZ(Fall).ToQuat();
	const FVector Streak(0.0035f, 0.0035f, 0.16f + 0.14f * GS->GetRain());
	TArray<FTransform> A, B;
	A.SetNum(Want); B.SetNum(Want);
	for (int32 i = 0; i < Want; ++i)
	{
		FDrop& D = Drops[i];
		if (D.Splash > 0.f)
		{
			// Yere carpinca kucuk halka.
			D.Splash -= DeltaSeconds;
			const float S = 0.03f + 0.09f * (1.f - D.Splash / 0.22f);
			B[i] = FTransform(FQuat::Identity, FVector(D.At.X, D.At.Y, D.Floor + 0.6f), FVector(S, S, 0.002f));
			A[i] = FTransform(FQuat::Identity, D.At, FVector::ZeroVector);
			if (D.Splash <= 0.f) { Respawn(D, Eye, false); }
			continue;
		}
		D.At += Fall * DeltaSeconds;
		B[i] = FTransform(FQuat::Identity, D.At, FVector::ZeroVector);
		if (D.At.Z < D.Floor) { D.Splash = 0.22f; A[i] = B[i]; continue; }
		if (D.At.Z < Eye.Z - 700.f || FVector::DistSquared2D(D.At, Eye) > FMath::Square(Radius * 1.3f)) { Respawn(D, Eye, false); }
		A[i] = FTransform(Tilt, D.At, Streak);
	}
	Rain->BatchUpdateInstancesTransforms(0, A, true, true, true);
	Rings->BatchUpdateInstancesTransforms(0, B, true, true, true);
}
