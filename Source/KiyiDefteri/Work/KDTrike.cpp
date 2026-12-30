#include "Work/KDTrike.h"
#include "KDCharacter.h"
#include "KDGameState.h"
#include "KDModels.h"
#include "KDPlayerState.h"
#include "KDSound.h"
#include "Business/KDBizData.h"
#include "Business/KDBusiness.h"
#include "Business/KDEconomy.h"
#include "Components/AudioComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"

namespace
{
	/** Govdenin yari olculeri. Alti 22 cm yukarida: kaldirim cikilir, duvara girilmez. */
	const FVector Half(124, 62, 58);
	constexpr float Rise = 80.f;
	const AKDGameState* StateOf(const UWorld* W) { return W ? W->GetGameState<AKDGameState>() : nullptr; }
}

// --- Kasa

AKDCargo::AKDCargo()
{
	Letter = 9;
	Serial = CargoSerial;
	bAlwaysRelevant = true;
	NetDormancy = DORM_Awake;
	Frame->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Frame->SetCanEverAffectNavigation(false);
	Sign->SetVisibility(false);
}

void AKDCargo::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const { Super::GetLifetimeReplicatedProps(OutLifetimeProps); DOREPLIFETIME(AKDCargo, Trike); }

FTransform AKDCargo::SlotAt(int32 Index) const
{
	const FVector Local(Index % 2 ? -32.f : -92.f, Index < 2 ? -29.f : 29.f, 55.f + AKDCrate::HalfZ);
	return FTransform(GetActorQuat(), GetActorTransform().TransformPosition(Local));
}

FString AKDCargo::Prompt(const AKDCharacter& Who, bool& bOk) const
{
	bOk = false;
	const AKDCrate* C = Who.GetHeld();
	if (!C || C->Letter == 7) { return FString(); }
	if (C->Letter < 4) { return TEXT("Kasa: depo kolisi kapıdan çıkmaz"); }
	if (FreeSlot() == INDEX_NONE) { return TEXT("Kasa dolu"); }
	bOk = true;
	return TEXT("Kasa: yükü koy");
}

void AKDCargo::Use(AKDCharacter& Who)
{
	Who.PlaceOnShelf(*this, FreeSlot());
	if (const AKDGameState* GS = StateOf(GetWorld())) { GS->Biz->Touch(); }
}

// --- Arac

AKDTrike::AKDTrike()
{
	PrimaryActorTick.bCanEverTick = true;
	bAlwaysRelevant = true;
	NetDormancy = DORM_Awake;
	SetNetUpdateFrequency(20.f);
	Tilt = CreateDefaultSubobject<USceneComponent>(TEXT("Tilt"));
	Tilt->SetupAttachment(Root);
	Hull = AddMesh(TEXT("Hull")); Dark = AddMesh(TEXT("Dark"), false); Glass = AddMesh(TEXT("Glass"), false); Eyes = AddMesh(TEXT("Eyes"), false);
	for (UStaticMeshComponent* C : { Hull.Get(), Dark.Get(), Glass.Get(), Eyes.Get() }) { C->SetupAttachment(Tilt); C->SetMobility(EComponentMobility::Movable); }
	Lamp = CreateDefaultSubobject<USpotLightComponent>(TEXT("Lamp"));
	Lamp->SetupAttachment(Tilt);
	Lamp->SetRelativeLocationAndRotation(FVector(122, 0, 70), FRotator(-6, 0, 0));
	Lamp->SetIntensityUnits(ELightUnits::Candelas);
	Lamp->SetIntensity(60.f);
	Lamp->SetLightColor(FColor::FromHex(TEXT("F6D9A0")));
	Lamp->SetOuterConeAngle(32.f); Lamp->SetInnerConeAngle(12.f);
	Lamp->SetAttenuationRadius(1800.f);
	Lamp->SetCastShadows(false);
	Lamp->SetVisibility(false);
}

void AKDTrike::BeginPlay()
{
	Super::BeginPlay();
	Dress(Hull, TEXT("SM_TriportorGovde"), TEXT("M_MetalSari"));
	Dress(Dark, TEXT("SM_TriportorKara"), TEXT("M_Lastik"));
	Dress(Glass, TEXT("SM_TriportorCam"), TEXT("M_Cam"));
	Dress(Eyes, TEXT("SM_TriportorFar"), TEXT("M_AmpulSicak"));
	Now.At = GetActorLocation(); Now.Yaw = GetActorRotation().Yaw;
	if (HasAuthority())
	{
		Move = Now;
		Cargo = GetWorld()->SpawnActor<AKDCargo>(GetActorLocation(), GetActorRotation());
		Cargo->Trike = this;
	}
	else { Now = Move; }
	Motor = KDSoundLoop(this, Root, TEXT("S_Motor"), 2600.f);
	OnRep_Driver();
}

void AKDTrike::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Seated) { Driver = nullptr; OnRep_Driver(); }
	Super::EndPlay(Reason);
}

void AKDTrike::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKDTrike, Driver); DOREPLIFETIME(AKDTrike, Cargo); DOREPLIFETIME(AKDTrike, Move);
	DOREPLIFETIME(AKDTrike, CareDay); DOREPLIFETIME(AKDTrike, FuelDay);
}

AKDTrike* AKDTrike::Get(const UWorld* W)
{
	for (TActorIterator<AKDTrike> It(W); It; ++It) { if (IsValid(*It)) { return *It; } }
	return nullptr;
}

AKDTrike* AKDTrike::Spawn(UWorld& W, FVector At, float Yaw)
{
	if (AKDTrike* Old = Get(&W)) { return Old; }
	return W.SpawnActor<AKDTrike>(At, FRotator(0, Yaw, 0));
}

bool AKDTrike::Pay(AKDCharacter& Who, int32 Amount, EKDMoney Kind, const TCHAR* Note)
{
	AKDGameState* GS = Who.GetWorld()->GetGameState<AKDGameState>();
	AKDPlayerState* PS = Who.GetPlayerState<AKDPlayerState>();
	if (GS->bLeased && GS->Till >= Amount && GS->Biz->Can(PS->GetPlayerName(), EKDBizCmd::Malzeme) && GS->Eco->Company(Kind, -Amount, Note)) { return true; }
	return PS->ChangeMoney(-Amount, Note, Kind);
}

bool AKDTrike::CareDue() const
{
	const AKDGameState* GS = StateOf(GetWorld());
	return GS && GS->GetClock().Day >= CareDay + FKDBizData::Get().Trike.CareDays;
}

FString AKDTrike::Prompt(const AKDCharacter& Who, bool& bOk) const
{
	bOk = false;
	if (Who.GetHeld()) { return FString(); }
	if (IsValid(Driver)) { return FString::Printf(TEXT("Triportörü %s sürüyor"), Driver->GetPlayerState() ? *Driver->GetPlayerState()->GetPlayerName() : TEXT("başkası")); }
	bOk = true;
	if (CareDue()) { return TEXT("Triportör: çalıştırmayı dene (bakımı gecikti, Cem'e sor)"); }
	const AKDGameState* GS = StateOf(GetWorld());
	return GS && FuelDay != GS->GetClock().Day ? FString::Printf(TEXT("Triportör: bin (bugünün yakıtı %d lira)"), FKDBizData::Get().Trike.Fuel) : TEXT("Triportör: bin");
}

void AKDTrike::Use(AKDCharacter& Who)
{
	const int32 Day = StateOf(GetWorld())->GetClock().Day;
	if (CareDue() && ++Tries < 3) { KDSoundAt(this, TEXT("S_Mars"), GetActorLocation()); Who.ClientTell(FString::Printf(TEXT("Öksürdü, sustu. (%d/3)"), Tries)); return; }
	Tries = 0;
	if (FuelDay != Day)
	{
		if (!Pay(Who, FKDBizData::Get().Trike.Fuel, EKDMoney::Bakim, TEXT("yakıt"))) { Who.ClientTell(TEXT("Yakıt parası yok.")); return; }
		FuelDay = Day;
	}
	Now.Speed = 0.f; Move = Now;
	Driver = &Who;
	LastTake = GetWorld()->GetTimeSeconds();
	OnRep_Driver();
	ForceNetUpdate();
}

void AKDTrike::OnRep_Driver()
{
	if (Seated == Driver) { return; }
	if (IsValid(Seated))
	{
		Seated->SetRide(nullptr);
		if (!HasAuthority() && Seated->IsLocallyControlled()) { Seated->SetActorLocation(ExitSpot(), false, nullptr, ETeleportType::TeleportPhysics); }
	}
	Seated = Driver;
	Input = FVector2D::ZeroVector;
	if (Seated) { Seated->SetRide(this); }
	// Yururken yol bulma haritasi her karede yenilenmesin: yalnizca park halindeyken engel sayilir.
	Hull->SetCanEverAffectNavigation(Seated == nullptr);
}

FTransform AKDTrike::Seat() const { return FTransform(FRotator(0, GetActorRotation().Yaw, 0), GetActorTransform().TransformPosition(FVector(26, 0, 110))); }

void AKDTrike::Grips(FVector& L, FVector& R) const
{
	const FTransform T = Tilt->GetComponentTransform();
	const float A = FMath::DegreesToRadians(Now.Steer * 25.f);
	const float S = 25.f * FMath::Sin(A), C = 25.f * FMath::Cos(A);
	L = T.TransformPosition(FVector(58 + S, -C, 104)); R = T.TransformPosition(FVector(58 - S, C, 104));
}

FVector AKDTrike::ExitSpot() const
{
	FCollisionQueryParams Q;
	Q.AddIgnoredActor(Driver);
	const FCollisionShape Body = FCollisionShape::MakeCapsule(34.f, 88.f);
	for (const FVector& L : { FVector(30, -108, 0), FVector(30, 108, 0), FVector(-180, 0, 0), FVector(180, 0, 0), FVector(-60, -112, 0), FVector(-60, 112, 0) })
	{
		FVector P = GetActorTransform().TransformPosition(L);
		float Z = 0.f;
		if (!Ground(P, Z)) { continue; }
		P.Z = Z + 95.f;
		if (!GetWorld()->OverlapBlockingTestByChannel(P, FQuat::Identity, ECC_Pawn, Body, Q)) { return P; }
	}
	return GetActorLocation() + FVector(0, 0, 260);
}

bool AKDTrike::Leave(FString& Why)
{
	if (!Driver) { return false; }
	if (FMath::Abs(Now.Speed) > 160.f) { Why = TEXT("Önce dur."); return false; }
	AKDCharacter* Out = Driver;
	const FVector At = ExitSpot();
	Now.Speed = 0.f; Now.Steer = 0.f; Move = Now;
	Driver = nullptr;
	OnRep_Driver();
	if (IsValid(Out)) { Out->SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics); Out->ForceNetUpdate(); }
	ForceNetUpdate();
	return true;
}

bool AKDTrike::Fits(const FVector& At, float Yaw) const
{
	FCollisionQueryParams Q;
	Q.AddIgnoredActor(this); Q.AddIgnoredActor(Driver); Q.AddIgnoredActor(Cargo);
	for (TActorIterator<AKDCrate> It(GetWorld()); It; ++It) { if (It->GetShelf() == Cargo || It->GetCarrier()) { Q.AddIgnoredActor(*It); } }
	return !GetWorld()->OverlapBlockingTestByChannel(At + FVector(0, 0, Rise), FQuat(FRotator(0, Yaw, 0)), ECC_Pawn, FCollisionShape::MakeBox(Half), Q);
}

bool AKDTrike::Ground(const FVector& At, float& Z) const
{
	FHitResult Hit;
	FCollisionQueryParams Q;
	Q.AddIgnoredActor(this); Q.AddIgnoredActor(Driver);
	if (!GetWorld()->LineTraceSingleByObjectType(Hit, At + FVector(0, 0, 50), At - FVector(0, 0, 60), FCollisionObjectQueryParams(ECC_WorldStatic), Q)) { return false; }
	Z = float(Hit.ImpactPoint.Z);
	return !(Hit.GetActor() && Hit.GetActor()->ActorHasTag(TEXT("Stairs")));
}

void AKDTrike::Simulate(float Dt)
{
	const AKDGameState* GS = StateOf(GetWorld());
	const float Gas = float(Input.Y);
	Now.Steer = FMath::FInterpConstantTo(Now.Steer, FMath::Clamp(float(Input.X), -1.f, 1.f), Dt, 3.2f);
	const float Brake = 620.f * (GS && GS->GetGroundWet() > 0.3f ? 0.9f : 1.f);
	if (Gas > 0.1f) { Now.Speed = Now.Speed < 0.f ? FMath::Min(0.f, Now.Speed + Brake * Dt) : FMath::Min(MaxSpeed, Now.Speed + 270.f * Dt); }
	else if (Gas < -0.1f) { Now.Speed = Now.Speed > 0.f ? FMath::Max(0.f, Now.Speed - Brake * Dt) : FMath::Max(-180.f, Now.Speed - 200.f * Dt); }
	else { Now.Speed = FMath::FInterpConstantTo(Now.Speed, 0.f, Dt, 170.f); }
	if (FMath::Abs(Now.Speed) < 1.f) { return; }

	const float Wheel = FMath::DegreesToRadians(FMath::Lerp(34.f, 10.f, FMath::Clamp(FMath::Abs(Now.Speed) / MaxSpeed, 0.f, 1.f))) * Now.Steer;
	const float Turn = FMath::RadiansToDegrees(Now.Speed * FMath::Tan(Wheel) / 198.f) * Dt;
	const FVector Old = Now.At;
	if (FMath::Abs(Turn) > 0.001f && (Fits(Old, Now.Yaw + Turn) || !Fits(Old, Now.Yaw)))
	{
		Now.Yaw = FRotator::NormalizeAxis(Now.Yaw + Turn);
		// Bakis aracla birlikte doner.
		if (APlayerController* PC = Driver->GetController<APlayerController>()) { PC->SetControlRotation(PC->GetControlRotation() + FRotator(0, Turn, 0)); }
	}
	const FVector Dir = FRotator(0, Now.Yaw, 0).Vector();
	FVector New = Old + Dir * Now.Speed * Dt;
	float Front = 0.f, Rear = 0.f;
	const bool bRoad = Ground(New + Dir * 118.f, Front) && Ground(New - Dir * 92.f, Rear) && FMath::Abs(Front - Rear) < 70.f;
	if (bRoad) { New.Z = (Front + Rear) * 0.5f; }
	const bool bStuck = !Fits(Old, Now.Yaw);
	if (bRoad && (bStuck || Fits(New, Now.Yaw))) { Now.At = New; return; }
	// Siyirma: duvara az aciyla degince hizi keserek kayar. Dik carpinca durur.
	if (bRoad)
	{
		for (const float Side : { 1.f, -1.f })
		{
			const float Try = Now.Yaw + Side * 2.f;
			const FVector P = Old + FRotator(0, Now.Yaw + Side * 14.f, 0).Vector() * Now.Speed * Dt;
			if (Fits(P, Try)) { Now.At = FVector(P.X, P.Y, New.Z); Now.Yaw = Try; Now.Speed *= FMath::Max(0.f, 1.f - 2.5f * Dt); return; }
		}
	}
	if (FMath::Abs(Now.Speed) > 380.f) { Driver->SendCrash(this); }
	Now.Speed = 0.f;
}

void AKDTrike::TakeMove(const AKDCharacter& From, const FKDTrikeMove& New)
{
	if (Driver != &From) { return; }
	// Hiz siniri sunucuda da gecerli. Paketler toplu gelebilir, bu yuzden paya yer var.
	const double T = GetWorld()->GetTimeSeconds();
	const float Room = MaxSpeed * 1.3f * float(FMath::Min(T - LastTake, 1.0)) + 120.f;
	const FVector A = New.At;
	if (A.ContainsNaN() || FVector::Dist(A, Now.At) > Room || !FMath::IsFinite(New.Yaw)) { return; }
	LastTake = T;
	Now.At = A; Now.Yaw = FRotator::NormalizeAxis(New.Yaw); Now.Speed = FMath::Clamp(New.Speed, -180.f, MaxSpeed); Now.Steer = FMath::Clamp(New.Steer, -1.f, 1.f);
	Move = Now;
}

void AKDTrike::TakeCrash(const AKDCharacter& From)
{
	const float T = float(GetWorld()->GetTimeSeconds());
	if (Driver != &From || T - CrashAt < 1.f) { return; }
	CrashAt = T;
	Spill();
}

void AKDTrike::Spill()
{
	int32 N = 0;
	for (TActorIterator<AKDCrate> It(GetWorld()); It; ++It)
	{
		AKDCrate* C = *It;
		if (C->GetShelf() != Cargo) { continue; }
		// Arkaya sacilir. Zemin aranir, bulunamazsa kasada kalir.
		FVector P = GetActorTransform().TransformPosition(FVector(-185.f - 55.f * (N / 2), N % 2 ? 40.f : -40.f, 0.f));
		float Z = 0.f;
		if (!Ground(P, Z)) { continue; }
		P.Z = Z + AKDCrate::HalfZ;
		++N;
		if (C->IsPacked()) { C->Quality = FMath::Max(10, C->Quality - 10); }
		C->DropAt(P, Now.Yaw + 20.f * N);
	}
	if (N && Driver) { Driver->ClientTell(FString::Printf(TEXT("Çarptın. %d koli yola döküldü, paketler zedelendi."), N)); }
}

void AKDTrike::CarryCargo()
{
	if (!Cargo) { return; }
	Cargo->SetActorTransform(Tilt->GetComponentTransform());
	for (TActorIterator<AKDCrate> It(GetWorld()); It; ++It) { if (It->GetShelf() == Cargo) { It->Snap(); } }
}

void AKDTrike::Settle(float Dt)
{
	const float Turn = Now.Steer * Now.Speed / MaxSpeed;
	Lean = FMath::FInterpTo(Lean, Turn * 5.f, Dt, 5.f);
	const FVector Dir = FRotator(0, Now.Yaw, 0).Vector();
	float F = 0.f, R = 0.f;
	if (Ground(Now.At + Dir * 118.f, F) && Ground(Now.At - Dir * 92.f, R)) { Pitch = FMath::FInterpTo(Pitch, FMath::RadiansToDegrees(FMath::Atan2(F - R, 210.f)), Dt, 8.f); }
	Tilt->SetRelativeRotation(FRotator(Pitch, 0, -Lean));
}

void AKDTrike::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority() && Driver && (!IsValid(Driver) || !Driver->GetController())) { Driver = nullptr; Now.Speed = 0.f; Move = Now; OnRep_Driver(); }
	const FVector Was = GetActorLocation();
	const float WasYaw = GetActorRotation().Yaw;
	const bool bMine = Seated && Seated->IsLocallyControlled();
	if (bMine)
	{
		// Uzun kare kucuk adimlara bolunur: yavas bilgisayarda da ayni hizla gider, duvarin icinden gecmez.
		for (float Left = FMath::Min(DeltaSeconds, 0.4f); Left > 0.f && Driver; Left -= 0.05f) { Simulate(FMath::Min(Left, 0.05f)); }
		Input = FVector2D::ZeroVector;
		if (HasAuthority()) { Move = Now; }
		else if ((SendIn -= DeltaSeconds) <= 0.f) { SendIn = 0.05f; Seated->SendRide(this, Now); }
		SetActorLocationAndRotation(Now.At, FRotator(0, Now.Yaw, 0));
	}
	else
	{
		if (!HasAuthority()) { Now = Move; }
		// Son paketten bu yana gecen sureyi hizla tamamla, sonra yumusakca yaklas.
		const FVector Goal = Now.At + FRotator(0, Now.Yaw, 0).Vector() * Now.Speed * 0.05f;
		const bool bFar = FVector::Dist(Was, Goal) > 500.f;
		const FVector P = bFar ? FVector(Goal) : FMath::VInterpTo(Was, Goal, DeltaSeconds, 12.f);
		const float Y = bFar ? Now.Yaw : FMath::RInterpTo(FRotator(0, WasYaw, 0), FRotator(0, Now.Yaw, 0), DeltaSeconds, 12.f).Yaw;
		if (!P.Equals(Was, 0.05) || FMath::Abs(FRotator::NormalizeAxis(Y - WasYaw)) > 0.05f) { SetActorLocationAndRotation(P, FRotator(0, Y, 0)); }
	}
	Settle(DeltaSeconds);
	CarryCargo();
	if (Seated) { Seated->SetActorLocationAndRotation(Seat().GetLocation(), Seat().GetRotation(), false, nullptr, ETeleportType::TeleportPhysics); }

	const AKDGameState* GS = StateOf(GetWorld());
	const float M = GS ? GS->GetClock().Minute : 600.f;
	Lamp->SetVisibility(Seated && (M > 1110.f || M < 420.f || GS->GetFog() > 0.4f));
	if (Motor)
	{
		if ((Seated != nullptr) != Motor->IsPlaying()) { if (Seated) { Motor->Play(); } else { Motor->Stop(); } }
		Motor->SetPitchMultiplier(0.8f + 0.9f * FMath::Abs(Now.Speed) / MaxSpeed);
	}
}

FString AKDTrike::DriveText() const { return FString::Printf(TEXT("W gaz · S fren · A D dön · E in      %d km/sa"), FMath::RoundToInt(FMath::Abs(Now.Speed) * 0.036f)); }
