#include "NPC/KDPatrol.h"
#include "KDCharacter.h"
#include "KDGameState.h"
#include "KDLook.h"
#include "KDPlayerState.h"
#include "KDProps.h"
#include "KDSound.h"
#include "KDWorld.h"
#include "Business/KDBizData.h"
#include "Business/KDBusiness.h"
#include "NPC/KDNpcData.h"
#include "Work/KDTrike.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"

namespace
{
	/** Tur, metre: Rihtim, bati ucu, Carsi, depo yolu. 196 m, saniyede 2,1 m: 93 saniye. */
	const FVector2D Way[] = { { 68, -1 }, { 5, -1 }, { 5, 34.5 }, { 68, 34.5 } };
	FVector World(const FVector2D& M) { return FVector(M.X * 100.0, -M.Y * 100.0, 0.0); }
	constexpr float Walk = 210.f, Run = 430.f;
	const AKDGameState* StateOf(const AActor* A) { return A->GetWorld()->GetGameState<AKDGameState>(); }
	bool InAlley(const FVector& P) { return P.Y < -5500.0; }
}

AKDPatrol::AKDPatrol()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(10.f);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Body->SetRelativeRotation(FRotator(0, -90, 0));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Look = CreateDefaultSubobject<UKDLookComponent>(TEXT("Look"));
	Torch = CreateDefaultSubobject<USpotLightComponent>(TEXT("Torch"));
	Torch->SetupAttachment(RootComponent);
	Torch->SetRelativeLocationAndRotation(FVector(38, 22, 118), FRotator(-7, 0, 0));
	Torch->SetIntensityUnits(ELightUnits::Candelas);
	Torch->SetIntensity(260.f);
	Torch->SetLightColor(FColor::FromHex(TEXT("DCE9F2")));
	Torch->SetOuterConeAngle(24.f); Torch->SetInnerConeAngle(10.f);
	Torch->SetAttenuationRadius(2600.f);
	Torch->SetVolumetricScatteringIntensity(3.f);
	Torch->SetCastShadows(true);
}

void AKDPatrol::BeginPlay()
{
	Super::BeginPlay();
	Look->Setup(Body);
	FKDLook L;
	L.Slot = 8; L.Body = 0; L.Skin = 2; L.Hair = 1; L.Beard = 2; L.Top = 1; L.Shoes = 1; L.Scarf = 0;
	L.Clamp();
	Look->Apply(L, EKDOutfit::Devriye);
	if (HasAuthority()) { At = World(Way[0]); Next = 1; }
	SetActorLocation(At);
	SetActorHiddenInGame(true);
}

void AKDPatrol::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKDPatrol, State); DOREPLIFETIME(AKDPatrol, Target); DOREPLIFETIME(AKDPatrol, At); DOREPLIFETIME(AKDPatrol, Yaw8);
}

AKDPatrol* AKDPatrol::Get(const UWorld* W) { for (TActorIterator<AKDPatrol> It(W); It; ++It) { return *It; } return nullptr; }

AKDCrate* AKDPatrol::Loot(const AKDCharacter& Who)
{
	auto Bad = [](const AKDCrate* C) { const FKDOrderDef* D = C ? FKDNpcData::Get().Order(C->Order) : nullptr; return D && D->Illegal; };
	if (Bad(Who.GetHeld())) { return Who.GetHeld(); }
	if (const AKDTrike* T = Who.GetRide()) { for (TActorIterator<AKDCrate> It(Who.GetWorld()); It; ++It) { if (It->GetShelf() == T->Cargo && Bad(*It)) { return *It; } } }
	return nullptr;
}

bool AKDPatrol::IsLit(const UWorld& W, const FVector& P)
{
	for (TActorIterator<AKDLamp> It(&W); It; ++It) { if (FVector::Dist2D(It->GetLight()->GetComponentLocation(), P) < 520.f) { return true; } }
	return false;
}

float AKDPatrol::RangeFor(const AKDCharacter& Who) const
{
	const AKDGameState* GS = StateOf(this);
	const FVector P = Who.GetActorLocation();
	// Fener huzmesi ya da sokak lambasi yuzunu gosterir, karanlikta ancak siluet secilir.
	const bool bBeam = FVector::DotProduct((P - GetActorLocation()).GetSafeNormal2D(), GetActorForwardVector()) > 0.94f;
	float R = Who.GetRide() || IsLit(*GetWorld(), P) ? 2600.f : bBeam ? 1800.f : 900.f;
	if (Who.bIsCrouched) { R *= 0.55f; }
	if (GS->GetRain() > 0.3f) { R *= 0.67f; }
	return R * (1.f - 0.5f * GS->GetFog());
}

bool AKDPatrol::Sees(const AKDCharacter& Who) const
{
	const FVector Eye = GetActorLocation() + FVector(0, 0, 165), To = Who.GetActorLocation() + FVector(0, 0, Who.bIsCrouched ? 0 : 45) - Eye;
	if (To.Size() > RangeFor(Who) || FVector::DotProduct(To.GetSafeNormal2D(), GetActorForwardVector()) < 0.5f) { return false; }
	FHitResult Hit;
	FCollisionQueryParams Q;
	Q.AddIgnoredActor(this); Q.AddIgnoredActor(&Who);
	if (Who.GetHeld()) { Q.AddIgnoredActor(Who.GetHeld()); }
	if (const AKDTrike* T = Who.GetRide()) { Q.AddIgnoredActor(T); for (TActorIterator<AKDCrate> It(GetWorld()); It; ++It) { if (It->GetShelf() == T->Cargo) { Q.AddIgnoredActor(*It); } } }
	return !GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + To, ECC_Visibility, Q);
}

void AKDPatrol::Suspect(AKDPlayerState& PS, int32 Amount)
{
	const int32 Limit = FKDBizData::Get().SuspicionLimit;
	const bool bWasOpen = PS.Get().Suspicion < Limit;
	PS.Edit().Suspicion = FMath::Min(100, PS.Get().Suspicion + Amount);
	if (bWasOpen && PS.Get().Suspicion >= Limit) { PS.Tell(TEXT("Hakkında konuşuluyor. Ortalık durulana kadar kimse sana yasal iş vermez.")); }
}

void AKDPatrol::Seize(AKDCharacter* Who, AKDCrate& Box, bool bCaught)
{
	AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	const FKDPatrolDef& D = FKDBizData::Get().Patrol;
	const FName Id = Box.Order;
	if (AKDCharacter* C = Cast<AKDCharacter>(Box.GetCarrier())) { C->DropHeld(); }
	Box.Destroy();
	AKDPlayerState* PS = Who ? Who->GetPlayerState<AKDPlayerState>() : nullptr;
	if (PS && bCaught)
	{
		const int32 Fine = FMath::Min(D.Fine, PS->Get().Money);
		if (Fine > 0) { PS->ChangeMoney(-Fine, TEXT("ceza"), EKDMoney::Borc); }
		Suspect(*PS, D.Caught);
		PS->Tell(FString::Printf(TEXT("Yakalandın. Sandığa el kondu, %d lira ceza kesildi."), Fine));
	}
	if (FKDOrder* O = GS->Orders.FindByPredicate([Id](const FKDOrder& X) { return X.Id == Id && X.State == EKDOrder::Acik; }))
	{
		// Kaybolan mal, isi alana borc yazilir.
		O->State = EKDOrder::Bozuldu; O->DoneDay = GS->GetClock().Day;
		for (APlayerState* P : GS->PlayerArray)
		{
			AKDPlayerState* X = Cast<AKDPlayerState>(P);
			if (!X || X->GetPlayerName() != O->Owner) { continue; }
			X->Edit().Debt += D.Debt; X->Edit().DebtDay = GS->GetClock().Day + D.DebtDays;
			X->Tell(FString::Printf(TEXT("Sandık gitti. Eren'e %d lira borçlandın, %d gün içinde öde."), D.Debt, D.DebtDays));
		}
	}
	GS->ForceNetUpdate();
	UE_LOG(LogTemp, Display, TEXT("DEVRIYE el koydu, yakalama %d"), bCaught);
}

void AKDPatrol::Lose()
{
	State = EKDPatrol::Tur;
	Target = nullptr;
	SeenAgo = 0.f;
	Alert.Reset();
	// Turun en yakin noktasindan surdurur.
	float Best = MAX_flt;
	for (int32 i = 0; i < int32(UE_ARRAY_COUNT(Way)); ++i) { const float X = float(FVector::Dist2D(World(Way[i]), GetActorLocation())); if (X < Best) { Best = X; Next = i; } }
	ForceNetUpdate();
}

void AKDPatrol::Answer(AKDCharacter& Who, int32 Choice)
{
	if (State != EKDPatrol::Sor || Target != &Who) { return; }
	AKDPlayerState* PS = Who.GetPlayerState<AKDPlayerState>();
	AKDCrate* Box = Loot(Who);
	const FKDPatrolDef& D = FKDBizData::Get().Patrol;
	if (!PS || !Box) { Lose(); return; }
	if (Choice == 0)
	{
		// Yalan ancak gunduz gercekten Selin'e balik goturduysen tutar.
		const AKDGameState* GS = StateOf(this);
		const bool bTrue = GS->Orders.ContainsByPredicate([&](const FKDOrder& O) { return O.Id == TEXT("selin_balik") && O.State == EKDOrder::Teslim && O.DoneDay == GS->GetClock().Day; });
		if (bTrue) { PS->Tell(TEXT("Devriye: Selin'in balığı mı? Sabah da seni gördüm. Geç oldu, git yat.")); Stun = 12.f; Lose(); return; }
		Suspect(*PS, D.Lie);
		PS->Tell(TEXT("Devriye: Selin bugün balık almadı. Aç bakalım sandığı."));
		Seize(&Who, *Box, true);
		Stun = 6.f; Lose();
	}
	else if (Choice == 1) { Seize(&Who, *Box, true); Stun = 6.f; Lose(); }
	else { bRan = true; State = EKDPatrol::Kos; Stun = 1.6f; SeenAgo = 0.f; LastSeen = Who.GetActorLocation(); PS->Tell(TEXT("Kaç! Gözden kaybol ya da Arka Geçit'e gir. F sandığı bırakır.")); ForceNetUpdate(); }
}

void AKDPatrol::DevPlace(const FVector& P, float InYaw) { At = P; Yaw = InYaw; Yaw8 = FRotator::CompressAxisToByte(Yaw); SetActorLocationAndRotation(P, FRotator(0, Yaw, 0)); Alert.Reset(); State = EKDPatrol::Tur; Target = nullptr; Stun = 0.f; bRan = false; }

void AKDPatrol::Step(const FVector& To, float Speed, float Dt)
{
	const FVector D = (To - At).GetSafeNormal2D();
	if (D.IsNearlyZero()) { return; }
	Yaw = FMath::FixedTurn(Yaw, float(D.Rotation().Yaw), 260.f * Dt);
	FVector P = FVector(At) + D * FMath::Min(double(Speed * Dt), FVector::Dist2D(To, At));
	FHitResult Hit;
	FCollisionQueryParams Q;
	Q.AddIgnoredActor(this); Q.AddIgnoredActor(Target);
	// Kovalarken duvardan gecmez, kenarindan kayar.
	if (GetWorld()->SweepSingleByObjectType(Hit, FVector(At) + FVector(0, 0, 100), P + FVector(0, 0, 100), FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(35.f), Q))
	{
		UE_LOG(LogTemp, Verbose, TEXT("DEVRIYE carpti %s: %s %s"), *At.ToString(), *GetNameSafe(Hit.GetActor()), Hit.GetActor() ? *Hit.GetActor()->GetActorNameOrLabel() : TEXT(""));
		// Sabit turda yola birakilmis bir sey onu kilitlemez, yalnizca kovalarken kayar.
		if (State == EKDPatrol::Kos) { P = FVector(At) + FVector::VectorPlaneProject(D * Speed * Dt, Hit.ImpactNormal); }
	}
	if (GetWorld()->LineTraceSingleByObjectType(Hit, P + FVector(0, 0, 90), P - FVector(0, 0, 200), FCollisionObjectQueryParams(ECC_WorldStatic), Q)) { P.Z = Hit.ImpactPoint.Z; }
	At = P;
}

void AKDPatrol::Think(float Dt)
{
	const AKDGameState* GS = StateOf(this);
	const FKDPatrolDef& D = FKDBizData::Get().Patrol;
	for (TActorIterator<AKDCharacter> It(GetWorld()); It; ++It)
	{
		AKDPlayerState* PS = It->GetPlayerState<AKDPlayerState>();
		if (!PS || It->IsSleeping()) { continue; }
		const AKDCrate* Box = Loot(**It);
		const bool bSees = Stun <= 0.f && Sees(**It);
		if (State == EKDPatrol::Kos && Target == *It)
		{
			if (bSees) { SeenAgo = 0.f; LastSeen = It->GetActorLocation(); }
			continue;
		}
		if (State != EKDPatrol::Tur) { continue; }
		float& A = Alert.FindOrAdd(*It);
		const float Was = A;
		if (bSees && Box)
		{
			const float Near = 1.f - float(FVector::Dist(It->GetActorLocation(), GetActorLocation())) / RangeFor(**It);
			A = FMath::Min(1.f, A + Dt * (0.5f + 1.5f * Near));
		}
		else { A = FMath::Max(0.f, A - 0.35f * Dt); }
		if (Was < 0.3f && A >= 0.3f) { PS->Tell(TEXT("Devriye bir şey gördü. Işıktan çık, siper al.")); }
		if (A >= 1.f)
		{
			State = EKDPatrol::Kos; Target = *It; SeenAgo = 0.f; LastSeen = It->GetActorLocation(); bRan = false;
			Suspect(*PS, D.Seen);
			PS->Tell(TEXT("Devriye: Dur! Ne taşıyorsun?"));
			UE_LOG(LogTemp, Display, TEXT("DEVRIYE gordu: %s"), *PS->GetPlayerName());
			ForceNetUpdate();
		}
		// Supheli gezene yuku olmasa da laf atar, gecede bir kez.
		else if (bSees && !Box && PS->Get().Suspicion >= D.AskAt && AskedNight != GS->GetClock().Day && FVector::Dist(It->GetActorLocation(), GetActorLocation()) < 900.f)
		{
			AskedNight = GS->GetClock().Day;
			PS->Tell(TEXT("Devriye: Bu saatte ne işin var? Gözüm üstünde."));
		}
	}
	// Yolda bulunan sahipsiz sandik.
	if (Stun <= 0.f && State != EKDPatrol::Sor)
	{
		for (TActorIterator<AKDCrate> It(GetWorld()); It; ++It)
		{
			const FKDOrderDef* O = It->GetCarrier() || It->GetShelf() ? nullptr : FKDNpcData::Get().Order(It->Order);
			if (!O || !O->Illegal || FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) > (State == EKDPatrol::Kos ? 1500.f : 350.f)) { continue; }
			AKDCharacter* Was = Target;
			if (State == EKDPatrol::Kos && Was) { if (AKDPlayerState* PS = Was->GetPlayerState<AKDPlayerState>()) { PS->Tell(TEXT("Devriye sandığın başında kaldı. Sen kurtuldun.")); } }
			Seize(nullptr, **It, false);
			Stun = 6.f; Lose();
			break;
		}
	}
}

void AKDPatrol::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const AKDGameState* GS = StateOf(this);
	if (!GS) { return; }
	if (HasAuthority())
	{
		const float M = GS->GetClock().Minute;
		const bool bOn = M >= From && M < Until;
		if (!bOn) { if (State != EKDPatrol::Yok) { State = EKDPatrol::Yok; Target = nullptr; Alert.Reset(); ForceNetUpdate(); } }
		else if (State == EKDPatrol::Yok) { State = EKDPatrol::Tur; At = World(Way[0]); Next = 1; Stun = 0.f; SetActorLocation(At); ForceNetUpdate(); }
		Stun = FMath::Max(0.f, Stun - DeltaSeconds);
		if (State != EKDPatrol::Yok && (ThinkIn += DeltaSeconds) >= 0.1f) { const float Dt = ThinkIn; ThinkIn = 0.f; Think(Dt); }
		if (State == EKDPatrol::Tur && Stun <= 0.f && !bHold)
		{
			Step(World(Way[Next]), Walk, DeltaSeconds);
			if (FVector::Dist2D(At, World(Way[Next])) < 30.0) { Next = (Next + 1) % int32(UE_ARRAY_COUNT(Way)); }
		}
		else if (State == EKDPatrol::Kos)
		{
			SeenAgo += DeltaSeconds;
			AKDPlayerState* PS = IsValid(Target) ? Target->GetPlayerState<AKDPlayerState>() : nullptr;
			AKDCrate* Box = PS ? Loot(*Target) : nullptr;
			if (!PS || !Box || SeenAgo > 4.f || InAlley(Target->GetActorLocation()))
			{
				if (PS && Box) { PS->Tell(TEXT("Devriye izini kaybetti.")); UE_LOG(LogTemp, Display, TEXT("DEVRIYE kaybetti")); }
				if (!Box || !PS || SeenAgo > 4.f || InAlley(Target->GetActorLocation())) { Lose(); }
			}
			else if (Stun <= 0.f)
			{
				Step(LastSeen, Run, DeltaSeconds);
				if (FVector::Dist2D(At, Target->GetActorLocation()) < 190.0 && SeenAgo < 0.5f && !(Target->GetRide() && FMath::Abs(Target->GetRide()->GetSpeed()) > 200.f))
				{
					if (bRan) { AKDCharacter* Who = Target; Seize(Who, *Box, true); Stun = 6.f; Lose(); }
					else { State = EKDPatrol::Sor; AskLeft = 12.f; Target->ClientOpenPatrol(this); ForceNetUpdate(); }
				}
			}
		}
		else if (State == EKDPatrol::Sor)
		{
			AskLeft -= DeltaSeconds;
			if (!IsValid(Target)) { Lose(); }
			else if (FVector::Dist2D(At, Target->GetActorLocation()) > 450.0 && Loot(*Target)) { Answer(*Target, 2); }
			else if (AskLeft <= 0.f || !Loot(*Target)) { Answer(*Target, 1); }
			else { Yaw = FMath::FixedTurn(Yaw, float((Target->GetActorLocation() - At).Rotation().Yaw), 260.f * DeltaSeconds); }
		}
		Yaw8 = FRotator::CompressAxisToByte(Yaw);
	}
	else { Yaw = FRotator::DecompressAxisFromByte(Yaw8); }

	// --- Goruntu
	const bool bHide = State == EKDPatrol::Yok;
	if (IsHidden() != bHide) { SetActorHiddenInGame(bHide); if (!bHide) { SetActorLocation(At); } }
	Torch->SetVisibility(!bHide);
	if (bHide) { return; }
	const FVector Was = GetActorLocation();
	const FVector Now = HasAuthority() || FVector::Dist(Was, At) > 600.0 ? FVector(At) : FMath::VInterpTo(Was, FVector(At), DeltaSeconds, 8.f);
	SetActorLocationAndRotation(Now, FRotator(0, FMath::RInterpTo(FRotator(0, GetActorRotation().Yaw, 0), FRotator(0, Yaw, 0), DeltaSeconds, 10.f).Yaw, 0));
	const float Moved = float(FVector::Dist2D(Was, Now));
	Moving = FMath::FInterpTo(Moving, DeltaSeconds > 0.f ? Moved / DeltaSeconds : 0.f, DeltaSeconds, 8.f);
	Look->Anim.Speed = Moving < 5.f ? 0.f : FMath::Min(Moving, 500.f);
	Look->Anim.Talk = State == EKDPatrol::Sor ? 1.f : 0.f;
	if (Moving > 40.f && (StepLeft -= Moved) <= 0.f) { StepLeft = Moving > 320.f ? 130.f : 80.f; KDSoundAt(this, FMath::RandBool() ? TEXT("S_AdimTas1") : TEXT("S_AdimTas2"), Now, 1.f, 2200.f); }
}
