#include "KDCharacter.h"
#include "KDSound.h"
#include "Work/KDTrike.h"
#include "NPC/KDPatrol.h"
#include "Work/KDTrade.h"
#include "Atmosphere/KDSettings.h"
#include "Business/KDBusiness.h"
#include "Business/KDStation.h"
#include "KDModels.h"
#include "Components/StaticMeshComponent.h"
#include "KDGameMode.h"
#include "KDGameState.h"
#include "KDHUD.h"
#include "KDPlayerState.h"
#include "KDRules.h"
#include "NPC/KDNpc.h"
#include "NPC/KDNpcDirector.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Misc/ConfigCacheIni.h"
#include "Net/UnrealNetwork.h"
#include "Online/KDTeam.h"

// --- Hareket

namespace
{
	class FKDSavedMove : public FSavedMove_Character
	{
	public:
		bool bRun = false;
		virtual void Clear() override { FSavedMove_Character::Clear(); bRun = false; }
		virtual uint8 GetCompressedFlags() const override { return FSavedMove_Character::GetCompressedFlags() | (bRun ? FLAG_Custom_0 : 0); }
		virtual bool CanCombineWith(const FSavedMovePtr& New, ACharacter* C, float MaxDelta) const override
		{
			return bRun == static_cast<const FKDSavedMove*>(New.Get())->bRun && FSavedMove_Character::CanCombineWith(New, C, MaxDelta);
		}
		virtual void SetMoveFor(ACharacter* C, float Dt, FVector const& Accel, FNetworkPredictionData_Client_Character& Data) override
		{
			FSavedMove_Character::SetMoveFor(C, Dt, Accel, Data);
			bRun = CastChecked<UKDMovement>(C->GetCharacterMovement())->bWantsRun;
		}
		virtual void PrepMoveFor(ACharacter* C) override
		{
			FSavedMove_Character::PrepMoveFor(C);
			CastChecked<UKDMovement>(C->GetCharacterMovement())->bWantsRun = bRun;
		}
	};
	class FKDPrediction : public FNetworkPredictionData_Client_Character
	{
	public:
		using FNetworkPredictionData_Client_Character::FNetworkPredictionData_Client_Character;
		virtual FSavedMovePtr AllocateNewMove() override { return FSavedMovePtr(new FKDSavedMove()); }
	};
}

void UKDMovement::UpdateFromCompressedFlags(uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);
	bWantsRun = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
}

FNetworkPredictionData_Client* UKDMovement::GetPredictionData_Client() const
{
	if (!ClientPredictionData) { const_cast<UKDMovement*>(this)->ClientPredictionData = new FKDPrediction(*this); }
	return ClientPredictionData;
}

float UKDMovement::GetMaxSpeed() const
{
	const AKDCharacter* C = Cast<AKDCharacter>(CharacterOwner);
	if (!C || MovementMode != MOVE_Walking) { return Super::GetMaxSpeed(); }
	if (C->IsBusy()) { return 0.f; }
	if (C->IsLoaded())
	{
		const AKDPlayerState* Own = C->GetPlayerState<AKDPlayerState>();
		return IsOnStairs() ? 120.f : IsCrouching() ? 110.f : Own && Own->Get().Gear >= 2 ? 230.f : 200.f;
	}
	if (IsCrouching()) { return 150.f; }
	if (!bWantsRun) { return 300.f; }
	// Yorgunluk yurumeyi hic yavaslatmaz, yalnizca kosmayi. Boylece ceza gibi degil, agirlik gibi hissedilir.
	const AKDPlayerState* PS = C->GetPlayerState<AKDPlayerState>();
	static const float Run[] = { 450.f, 450.f, 405.f, 360.f };
	return Run[PS ? UKDRules::Band(PS->GetEnergy()) : 0];
}

bool UKDMovement::CanAttemptJump() const
{
	const AKDCharacter* C = Cast<AKDCharacter>(CharacterOwner);
	return Super::CanAttemptJump() && C && !C->IsLoaded() && !C->IsBusy();
}

bool UKDMovement::IsOnStairs() const
{
	const AActor* Floor = CurrentFloor.HitResult.GetActor();
	return Floor && Floor->ActorHasTag(TEXT("Stairs"));
}

// --- Kurulum

AKDCharacter::AKDCharacter(const FObjectInitializer& Init)
	: Super(Init.SetDefaultSubobjectClass<UKDMovement>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;
	// En fazla dort oyuncu var: tasidiklari koli ve oyuncu listesi icin hepsi hep bilinir. Saniyede 100 yerine 30 kez.
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(30.f);
	GetCapsuleComponent()->InitCapsuleSize(32.f, 88.f);
	UCharacterMovementComponent* M = GetCharacterMovement();
	M->MaxAcceleration = 1400.f;
	M->BrakingDecelerationWalking = 1400.f;
	M->JumpZVelocity = 330.f;
	M->AirControl = 0.25f;
	M->GetNavAgentPropertiesRef().bCanCrouch = true;
	M->SetCrouchedHalfHeight(60.f);

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(14.f, 0.f, 76.f));
	Camera->bUsePawnControlRotation = true;

	Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Arm"));
	Arm->SetupAttachment(GetCapsuleComponent());
	Arm->SetRelativeLocation(FVector(0, 0, 62));
	Arm->TargetArmLength = 210.f;
	Arm->SocketOffset = FVector(0, 48, 12);
	Arm->ProbeSize = 14.f;
	Arm->bUsePawnControlRotation = true;
	Arm->bEnableCameraLag = true;
	Arm->CameraLagSpeed = 18.f;
	ShoulderCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ShoulderCamera"));
	ShoulderCamera->SetupAttachment(Arm);
	ShoulderCamera->SetAutoActivate(false);

	GetMesh()->SetRelativeLocationAndRotation(FVector(0, 0, -89), FRotator(0, -90, 0));
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Look = CreateDefaultSubobject<UKDLookComponent>(TEXT("Look"));
	Ghost = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ghost"));
	Ghost->SetupAttachment(GetCapsuleComponent());
	Ghost->SetUsingAbsoluteLocation(true); Ghost->SetUsingAbsoluteRotation(true); Ghost->SetUsingAbsoluteScale(true);
	Ghost->SetCollisionProfileName(TEXT("NoCollision"));
	Ghost->SetCanEverAffectNavigation(false);
	Ghost->SetCastShadow(false);
	Ghost->SetVisibility(false);
}

void AKDCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKDCharacter, Held);
	DOREPLIFETIME(AKDCharacter, Bed);
	DOREPLIFETIME(AKDCharacter, bWorking);
	DOREPLIFETIME(AKDCharacter, BusyUntil);
}

void AKDCharacter::BeginPlay()
{
	Super::BeginPlay();
	Look->Setup(GetMesh());
	LastYaw = GetActorRotation().Yaw;
	const TCHAR* S = TEXT("KiyiDefteri");
	GConfig->GetFloat(S, TEXT("MouseSpeed"), MouseSpeed, GGameUserSettingsIni);
	GConfig->GetFloat(S, TEXT("ViewAngle"), ViewAngle, GGameUserSettingsIni);
	GConfig->GetBool(S, TEXT("Shoulder"), bShoulder, GGameUserSettingsIni);
	if (FParse::Param(FCommandLine::Get(), TEXT("Omuz"))) { bShoulder = true; }
}

void AKDCharacter::ApplySettings()
{
	const TCHAR* S = TEXT("KiyiDefteri");
	GConfig->SetFloat(S, TEXT("MouseSpeed"), MouseSpeed, GGameUserSettingsIni);
	GConfig->SetFloat(S, TEXT("ViewAngle"), ViewAngle, GGameUserSettingsIni);
	GConfig->SetBool(S, TEXT("Shoulder"), bShoulder, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
	UpdateView();
}

void AKDCharacter::UpdateView()
{
	const bool bFirst = IsLocallyControlled() && !bShoulder;
	Camera->SetActive(!bShoulder);
	ShoulderCamera->SetActive(bShoulder);
	Camera->SetFieldOfView(ViewAngle);
	ShoulderCamera->SetFieldOfView(ViewAngle);
	Look->SetFirstPerson(bFirst);
}

// --- Girdi

void AKDCharacter::CreateInput()
{
	if (Mapping) { return; }
	auto MakeAction = [this](const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* A = NewObject<UInputAction>(this, Name);
		A->ValueType = Type;
		return A;
	};
	MoveAction = MakeAction(TEXT("IA_Move"), EInputActionValueType::Axis2D);
	LookAction = MakeAction(TEXT("IA_Look"), EInputActionValueType::Axis2D);
	Mapping = NewObject<UInputMappingContext>(this, TEXT("IMC_Default"));
	auto MapMove = [this](const FKey& Key, bool bForward, bool bNegative)
	{
		FEnhancedActionKeyMapping& M = Mapping->MapKey(MoveAction, Key);
		if (bForward) { M.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(Mapping)); }
		if (bNegative) { M.Modifiers.Add(NewObject<UInputModifierNegate>(Mapping)); }
	};
	MapMove(EKeys::W, true, false);  MapMove(EKeys::Up, true, false);
	MapMove(EKeys::S, true, true);   MapMove(EKeys::Down, true, true);
	MapMove(EKeys::D, false, false); MapMove(EKeys::Right, false, false);
	MapMove(EKeys::A, false, true);  MapMove(EKeys::Left, false, true);
	Mapping->MapKey(LookAction, EKeys::Mouse2D);
}

void AKDCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();
	CreateInput();
	if (const APlayerController* PC = GetController<APlayerController>())
	{
		if (auto* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer())) { Sub->AddMappingContext(Mapping, 0); }
	}
	UpdateView();
}

void AKDCharacter::SetupPlayerInputComponent(UInputComponent* Input)
{
	Super::SetupPlayerInputComponent(Input);
	CreateInput();
	UEnhancedInputComponent* EI = CastChecked<UEnhancedInputComponent>(Input);
	EI->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AKDCharacter::Move);
	EI->BindAction(LookAction, ETriggerEvent::Triggered, this, &AKDCharacter::LookAround);

	// Dugmeler: tus, basinca, birakinca.
	auto Button = [this, EI](const FKey& Key, TFunction<void()> Down, TFunction<void()> Up = nullptr)
	{
		UInputAction* A = NewObject<UInputAction>(this);
		A->ValueType = EInputActionValueType::Boolean;
		Buttons.Add(A);
		Mapping->MapKey(A, Key);
		EI->BindActionValueLambda(A, ETriggerEvent::Started, [Down](const FInputActionValue&) { Down(); });
		if (Up) { EI->BindActionValueLambda(A, ETriggerEvent::Completed, [Up](const FInputActionValue&) { Up(); }); }
	};
	auto Free = [this]() { AKDHUD* H = Screen(); return !H || !H->IsPanelOpen(); };
	UKDMovement* M = CastChecked<UKDMovement>(GetCharacterMovement());
	Button(EKeys::E, [this, Free]() { if (Free()) { Interact(); } });
	Button(EKeys::F, [this, Free]() { if (Free()) { ServerDrop(); } });
	Button(EKeys::SpaceBar, [this, Free]() { if (Free()) { Jump(); } }, [this]() { StopJumping(); });
	Button(EKeys::LeftShift, [M]() { M->bWantsRun = true; }, [M]() { M->bWantsRun = false; });
	Button(EKeys::C, [this, Free]() { if (Free()) { if (bIsCrouched) { UnCrouch(); } else { Crouch(); } } });
	Button(EKeys::V, [this, Free]() { if (Free()) { bShoulder = !bShoulder; ApplySettings(); } });
	Button(EKeys::T, [this, Free]() { if (Free()) { ServerSkipPhase(); } });
	Button(EKeys::Tab, [this]() { if (AKDHUD* H = Screen()) { H->TogglePockets(); } });
	Button(EKeys::Escape, [this]() { if (AKDHUD* H = Screen()) { H->ToggleMenu(); } });
	Button(EKeys::F4, [this]() { if (AKDHUD* H = Screen()) { H->ToggleCinema(); } });
	Button(EKeys::F3, [this]() { if (AKDHUD* H = Screen()) { H->ToggleStopwatch(); } });
	const FKey Digits[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
	for (int32 i = 0; i < 9; ++i) { Button(Digits[i], [this, i]() { if (AKDHUD* H = Screen()) { H->Pick(i); } }); }
}

AKDHUD* AKDCharacter::Screen() const
{
	const APlayerController* PC = GetController<APlayerController>();
	return PC ? Cast<AKDHUD>(PC->GetHUD()) : nullptr;
}

void AKDCharacter::Move(const FInputActionValue& Value)
{
	const AKDHUD* H = Screen();
	if (H && H->IsPanelOpen()) { return; }
	const FVector2D V = Value.Get<FVector2D>();
	if (Ride) { Ride->Drive(V); return; }
	const FRotationMatrix Yaw(FRotator(0.f, GetControlRotation().Yaw, 0.f));
	AddMovementInput(Yaw.GetUnitAxis(EAxis::X), V.Y);
	AddMovementInput(Yaw.GetUnitAxis(EAxis::Y), V.X);
}

void AKDCharacter::LookAround(const FInputActionValue& Value)
{
	const AKDHUD* H = Screen();
	if (H && H->IsPanelOpen()) { return; }
	// Mouse2D yukari hareketi pozitif verir; pitch girdisinde yukari bakis negatiftir.
	const FVector2D V = Value.Get<FVector2D>() * MouseSpeed;
	AddControllerYawInput(V.X);
	AddControllerPitchInput(-V.Y);
}

// --- Etkilesim

void AKDCharacter::FindFocus()
{
	Focus = nullptr;
	FocusText.Reset();
	bFocusOk = false;
	bPlacing = false;
	if (Ride) { FocusText = Ride->DriveText(); return; }
	const APlayerController* PC = GetController<APlayerController>();
	if (!PC || IsBusy()) { return; }
	if (Held && Held->IsEquipment() && UKDBusinessComponent::IsInsideShop(GetActorLocation()))
	{
		// Ekipman tasirken hedef nesne degil, onundeki bos yerdir.
		FVector At; float Yaw = 0.f; FString Why;
		const AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
		bPlacing = true;
		bFocusOk = GS && GS->Biz->FindPlace(*this, Held->Item, At, Yaw, Why);
		const FString N = FKDBizData::Get().ItemName(Held->Item);
		FocusText = bFocusOk ? N + TEXT(": buraya kur") : N + TEXT(": ") + Why;
		return;
	}
	FVector Eye;
	FRotator Rot;
	PC->GetPlayerViewPoint(Eye, Rot);
	const FVector Dir = Rot.Vector();
	float Best = -1.f;
	auto Try = [&](AActor* A)
	{
		const IKDUsable* U = CastChecked<IKDUsable>(A);
		const FVector P = U->FocusPoint();
		const float Dist = FVector::Dist(P, GetPawnViewLocation());
		if (Dist > AKDInteractable::Reach) { return; }
		// Bakisin ortasina en yakin olan kazanir, yakinlik yalnizca esitligi bozar.
		const float Score = FVector::DotProduct(Dir, (P - Eye).GetSafeNormal()) - Dist * 0.0003f;
		if (Score < 0.80f || Score <= Best) { return; }
		bool bOk = false;
		const FString Text = U->Prompt(*this, bOk);
		if (Text.IsEmpty()) { return; }
		FHitResult Hit;
		FCollisionQueryParams Q;
		Q.AddIgnoredActor(this);
		Q.AddIgnoredActor(A);
		// Raf ile ustundeki koliler birbirini kapatmaz: dolu raftaki bos goze de koli konabilir.
		const AActor* On = Cast<AKDShelf>(A) ? A : Cast<AKDCrate>(A) ? Cast<AKDCrate>(A)->GetShelf() : nullptr;
		if (const AKDCargo* Box = Cast<AKDCargo>(On)) { Q.AddIgnoredActor(Box->Trike); }
		if (On) { Q.AddIgnoredActor(On); for (TActorIterator<AKDCrate> C(GetWorld()); C; ++C) { if (C->GetShelf() == On) { Q.AddIgnoredActor(*C); } } }
		if (GetWorld()->LineTraceSingleByChannel(Hit, GetPawnViewLocation(), P, ECC_Visibility, Q)) { return; }
		Best = Score; Focus = A; FocusText = Text; bFocusOk = bOk;
	};
	for (TActorIterator<AKDInteractable> It(GetWorld()); It; ++It) { Try(*It); }
	for (TActorIterator<AKDNpc> It(GetWorld()); It; ++It) { Try(*It); }
}

void AKDCharacter::Interact()
{
	if (IsSleeping()) { ServerWake(); return; }
	if (Ride) { ServerLeaveRide(Ride->GetMove()); return; }
	if (bPlacing) { if (bFocusOk) { ServerInstall(); } return; }
	if (Focus && bFocusOk) { ServerInteract(Focus); }
}

void AKDCharacter::ServerInteract_Implementation(AActor* Target)
{
	// Istemcinin sozune guvenilmez: mesafe, durum ve izin burada yeniden bakilir.
	IKDUsable* U = Cast<IKDUsable>(Target);
	if (!U || IsBusy() || FVector::Dist(U->FocusPoint(), GetPawnViewLocation()) > AKDInteractable::ServerReach) { return; }
	const AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	if (GS && GS->bLobby && !Target->IsA<AKDDoor>() && !Target->IsA<AKDWardrobe>()) { ClientTell(TEXT("Oyun başlayınca kullanabilirsin.")); return; }
	bool bOk = false;
	const FString Text = U->Prompt(*this, bOk);
	if (bOk) { U->Use(*this); } else if (!Text.IsEmpty()) { ClientTell(Text); }
}

bool AKDCharacter::IsBusy() const
{
	const AGameStateBase* GS = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	return Bed || Ride || bWorking || (GS && GS->GetServerWorldTimeSeconds() < BusyUntil);
}

void AKDCharacter::SetRide(AKDTrike* T)
{
	Ride = T;
	UCharacterMovementComponent* M = GetCharacterMovement();
	if (HasAuthority()) { SetReplicateMovement(T == nullptr); }
	GetCapsuleComponent()->SetCollisionEnabled(T ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	bUseControllerRotationYaw = T == nullptr;
	if (T)
	{
		UnCrouch();
		M->StopMovementImmediately();
		M->DisableMovement();
		M->SetComponentTickEnabled(false);
		// Arac once ilerler, oturan ayni karede izler.
		AddTickPrerequisiteActor(T);
		if (IsLocallyControlled()) { Controller->SetControlRotation(FRotator(-4, T->GetActorRotation().Yaw, 0)); }
	}
	else
	{
		M->SetComponentTickEnabled(true);
		M->SetMovementMode(MOVE_Walking);
		// Surerken adim bildirilmedi. Sunucu bu arayi tek adim sayip saatini ileri alirsa sonraki adimlar "eskimis" diye atilir;
		// iki taraf da saati bastan baslatir.
		if (HasAuthority() && !IsLocallyControlled()) { M->ResetPredictionData_Server(); }
		else if (IsLocallyControlled() && !HasAuthority()) { M->ResetPredictionData_Client(); }
	}
}

void AKDCharacter::SendRide(AKDTrike* T, const FKDTrikeMove& M) { ServerRide(T, M); }
void AKDCharacter::ServerRide_Implementation(AKDTrike* T, const FKDTrikeMove& M) { if (T) { T->TakeMove(*this, M); } }
void AKDCharacter::ServerCrash_Implementation(AKDTrike* T) { if (T) { T->TakeCrash(*this); } }
// Son hal istekle birlikte gelir: yolda kalan paketler yuzunden arac hala hizli gorunmesin.
void AKDCharacter::ServerLeaveRide_Implementation(const FKDTrikeMove& Last) { FString Why; if (Ride && !IsLocallyControlled()) { Ride->TakeMove(*this, Last); } if (Ride && !Ride->Leave(Why) && !Why.IsEmpty()) { ClientTell(Why); } }

void AKDCharacter::SetHeld(AKDCrate* C)
{
	Held = C;
	const AKDPlayerState* PS = GetPlayerState<AKDPlayerState>();
	BusyUntil = GetWorld()->GetGameState()->GetServerWorldTimeSeconds() + (PS ? PS->Get().LiftSeconds(PS->GetEnergy()) : 0.7f);
	ForceNetUpdate();
}

void AKDCharacter::PlaceOnShelf(AKDShelf& Shelf, int32 Slot)
{
	if (!Held || Slot == INDEX_NONE) { return; }
	Held->PutOn(Shelf, Slot);
	Held = nullptr;
	BusyUntil = GetWorld()->GetGameState()->GetServerWorldTimeSeconds() + 0.45f;
	ForceNetUpdate();
}

void AKDCharacter::ConsumeHeld()
{
	AKDCrate* C = Held;
	if (!HasAuthority() || !C) { return; }
	Held = nullptr; Following = nullptr;
	C->Destroy();
	ForceNetUpdate();
}

void AKDCharacter::DropHeld()
{
	if (!HasAuthority() || !Held) { return; }
	// Once ileri, sonra asagi taranir: koli duvarin icine veya baska kolinin ustune gecmez.
	const FCollisionShape Shape = FCollisionShape::MakeBox(FVector(AKDCrate::HalfX, AKDCrate::HalfY, AKDCrate::HalfZ - 2.f));
	FCollisionQueryParams Q;
	Q.AddIgnoredActor(this);
	Q.AddIgnoredActor(Held);
	const FQuat Rot = GetActorQuat();
	const FVector Start = GetActorLocation() + FVector(0, 0, 10);
	FVector Spot = Start + GetActorForwardVector() * 72.f;
	FHitResult Hit;
	if (GetWorld()->SweepSingleByChannel(Hit, Start, Spot, Rot, ECC_Pawn, Shape, Q)) { Spot = Hit.Location; }
	if (GetWorld()->SweepSingleByChannel(Hit, Spot, Spot - FVector(0, 0, 400), Rot, ECC_Pawn, Shape, Q)) { Spot = Hit.Location; }
	Held->DropAt(Spot - FVector(0, 0, 0), GetActorRotation().Yaw);
	Held = nullptr;
	BusyUntil = GetWorld()->GetGameState()->GetServerWorldTimeSeconds() + 0.4f;
	ForceNetUpdate();
}

FTransform AKDCharacter::HoldTransform() const
{
	const float Feet = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float Tremble = TiredShown > 0.85f ? FMath::Sin(GetWorld()->GetTimeSeconds() * 31.f) * 0.5f : 0.f;
	FVector P = GetActorLocation() + GetActorForwardVector() * 47.f;
	P.Z = Feet + (bIsCrouched ? 78.f : 112.f) - 5.f * TiredShown + Tremble;
	return FTransform(GetActorRotation(), P);
}

void AKDCharacter::SetSleeping(AKDBed* InBed)
{
	AKDPlayerState* PS = GetPlayerState<AKDPlayerState>();
	const AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	if (!PS || !GS || InBed == Bed) { return; }
	AKDBed* Old = Bed;
	Bed = InBed;
	PS->bSleeping = Bed != nullptr;
	if (Bed) { PS->BedMinute = GS->GetClock().Minute; }
	else if (Old) { SetActorLocation(Old->WakeSpot(), false, nullptr, ETeleportType::TeleportPhysics); }
	OnRep_Bed();
	PS->ForceNetUpdate();
	ForceNetUpdate();
}

void AKDCharacter::OnRep_Bed()
{
	GetCapsuleComponent()->SetCollisionEnabled(Bed ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	if (Bed)
	{
		GetCharacterMovement()->StopMovementImmediately();
		GetCharacterMovement()->DisableMovement();
		if (HasAuthority()) { SetActorLocation(Bed->GetActorLocation() + FVector(0, 0, 140), false, nullptr, ETeleportType::TeleportPhysics); }
		// Manken: on yuzu (+Y) yukari, bas tarafi (+Z) yatagin -X ucuna.
		const FQuat Lie = FRotationMatrix::MakeFromYZ(FVector::UpVector, -Bed->GetActorForwardVector()).ToQuat();
		GetMesh()->SetUsingAbsoluteLocation(true);
		GetMesh()->SetUsingAbsoluteRotation(true);
		GetMesh()->SetWorldLocationAndRotation(Bed->GetActorLocation() + Bed->GetActorForwardVector() * 82.f + FVector(0, 0, 62), Lie);
	}
	else
	{
		GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		GetMesh()->SetUsingAbsoluteLocation(false);
		GetMesh()->SetUsingAbsoluteRotation(false);
		GetMesh()->SetRelativeLocationAndRotation(FVector(0, 0, -89), FRotator(0, -90, 0));
	}
}

void AKDCharacter::SetWorking(bool bNew)
{
	bWorking = bNew;
	if (!bNew) { for (TActorIterator<AKDStation> It(GetWorld()); It; ++It) { It->Leave(this); } for (TActorIterator<AKDBench> It(GetWorld()); It; ++It) { It->Leave(this); } }
	ForceNetUpdate();
}

void AKDCharacter::UpdateGhost()
{
	if (!bPlacing || !Held) { if (Ghost->IsVisible()) { Ghost->SetVisibility(false); } return; }
	if (GhostItem != Held->Item)
	{
		GhostItem = Held->Item;
		if (const FKDEquipDef* D = FKDBizData::Get().Equip(GhostItem)) { Ghost->SetStaticMesh(KDModel(*D->Model)); }
	}
	FVector At; float Yaw = 0.f; FString Why;
	const AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	if (GS) { GS->Biz->FindPlace(*this, Held->Item, At, Yaw, Why); }
	Ghost->SetWorldLocationAndRotation(At, FRotator(0, Yaw, 0));
	Ghost->SetMaterial(0, KDMaterial(bFocusOk ? TEXT("M_Siva") : TEXT("M_Pas")));
	Ghost->SetVisibility(true);
}

// --- Her kare

void AKDCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (const AKDPlayerState* PS = GetPlayerState<AKDPlayerState>())
	{
		Look->Apply(PS->Get().Look, PS->GetOutfit());
		static const float Shown[] = { 0.f, 0.3f, 0.65f, 1.f };
		TiredShown = FMath::FInterpTo(TiredShown, Shown[UKDRules::Band(PS->GetEnergy())], DeltaSeconds, 1.5f);
	}
	if (IsLocallyControlled())
	{
		if (!bViewReady && GetMesh()->GetSkeletalMeshAsset()) { bViewReady = true; UpdateView(); }
		FindFocus();
		UpdateGhost();
		// Comelince ve merdivende kamera basamak basamak ziplamasin.
		const float Want = Ride ? 42.f : bIsCrouched ? 44.f : 76.f;
		FVector C = Camera->GetRelativeLocation();
		C.Z = FMath::FInterpTo(C.Z, Want, DeltaSeconds, 12.f);
		Camera->SetRelativeLocation(C);
	}
	UpdateAnim(DeltaSeconds);
}

void AKDCharacter::UpdateAnim(float DeltaSeconds)
{
	FKDAnimInput& A = Look->Anim;
	const FVector V = GetVelocity();
	const float Speed = V.Size2D();
	const float Yaw = GetActorRotation().Yaw;
	A.Speed = Speed;
	if (Speed > 5.f) { A.Direction = FRotator::NormalizeAxis(V.Rotation().Yaw - Yaw); }
	A.Pitch = FRotator::NormalizeAxis(GetBaseAimRotation().Pitch);
	A.bInAir = GetCharacterMovement()->IsFalling();
	A.Crouch = bIsCrouched ? 1.f : 0.f;
	A.Tired = TiredShown;
	A.bLying = IsSleeping();
	A.Work = bWorking ? 1.f : 0.f;
	A.Sit = Ride ? 1.f : 0.f;
	Arm->TargetArmLength = FMath::FInterpTo(Arm->TargetArmLength, Ride ? 430.f : 210.f, DeltaSeconds, 5.f);
	Arm->SocketOffset.Z = Ride ? 90.f : 12.f;
	Arm->bDoCollisionTest = Ride == nullptr;

	// Yerinde donus: govde once belden doner, 50 dereceyi asinca ayaklar adim atarak yetisir.
	TurnYaw = FRotator::NormalizeAxis(TurnYaw + Yaw - LastYaw);
	LastYaw = Yaw;
	if (Speed > 10.f || IsSleeping() || Ride) { bTurning = false; TurnYaw = FMath::FInterpTo(TurnYaw, 0.f, DeltaSeconds, 10.f); }
	else
	{
		TurnYaw = FMath::Clamp(TurnYaw, -75.f, 75.f);
		if (FMath::Abs(TurnYaw) > 50.f) { bTurning = true; }
		if (bTurning)
		{
			TurnYaw = FMath::FInterpConstantTo(TurnYaw, 0.f, DeltaSeconds, 160.f);
			A.Speed = 140.f;
			A.Direction = TurnYaw > 0.f ? 90.f : -90.f;
			bTurning = FMath::Abs(TurnYaw) > 2.f;
		}
	}
	A.TurnYaw = TurnYaw;
	if (!IsSleeping())
	{
		GetMesh()->SetRelativeRotation(FRotator(0, -90.f - TurnYaw, 0));
		FVector L = GetMesh()->GetRelativeLocation();
		L.Z = -GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 1.f;
		GetMesh()->SetRelativeLocation(L);
	}

	// Eller koliyi izler. Rafa konurken koli yerine oturana kadar birakmaz.
	if (!IsValid(Following)) { Following = nullptr; }
	if (Held) { Following = Held; FollowLeft = 0.4f; }
	else { FollowLeft -= DeltaSeconds; if (FollowLeft <= 0.f) { Following = nullptr; } }
	A.bHands = Following != nullptr && !IsSleeping();
	if (A.bHands) { Following->Grips(A.HandL, A.HandR); }
	if (Ride) { A.bHands = true; Ride->Grips(A.HandL, A.HandR); }
	KDFootstep(*this, StepLeft, Speed * DeltaSeconds);

	// Ayaklar basamaga ve yokusa oturur. Yalnizca yakindakilerde.
	const APlayerController* Viewer = GetWorld()->GetFirstPlayerController();
	const bool bNear = Viewer && Viewer->GetPawn() && FVector::Dist(Viewer->GetPawn()->GetActorLocation(), GetActorLocation()) < 1500.f;
	auto Foot = [&](const TCHAR* Bone, float& Out)
	{
		float Want = 0.f;
		if (bNear && !A.bInAir && !A.bLying && !Ride)
		{
			const float Base = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			FVector P = GetMesh()->GetSocketLocation(Bone);
			FHitResult Hit;
			FCollisionQueryParams Q;
			Q.AddIgnoredActor(this);
			if (GetWorld()->LineTraceSingleByChannel(Hit, FVector(P.X, P.Y, Base + 45.f), FVector(P.X, P.Y, Base - 35.f), ECC_Pawn, Q)) { Want = FMath::Clamp(float(Hit.Location.Z) - Base + 2.f, -26.f, 26.f); if (FMath::Abs(Want) < 3.f) { Want = 0.f; } }
		}
		Out = FMath::FInterpTo(Out, Want, DeltaSeconds, 14.f);
	};
	Foot(TEXT("foot_l"), A.FootL);
	Foot(TEXT("foot_r"), A.FootR);

	// NPC ile konusurken ona bak ve el hareketi yap.
	A.Talk = 0.f;
	A.bLookAt = false;
	for (TActorIterator<AKDNpc> It(GetWorld()); It; ++It)
	{
		if (It->GetPartner() == this) { A.Talk = 0.6f; A.bLookAt = true; A.LookAt = It->FocusPoint() + FVector(0, 0, 15); }
	}
}

// --- Sunucu istekleri

void AKDCharacter::ServerDrop_Implementation()
{
	if (IsBusy() || !Held) { return; }
	// Yururken birakilan koli yere carpar, sesi duyulur.
	const bool bCrash = GetVelocity().Size2D() > 120.f && Held->Letter < 4;
	DropHeld();
	AKDNpcDirector* Dir = AKDNpcDirector::Get(GetWorld());
	if (bCrash && Dir) { Dir->Report(GetPlayerState<AKDPlayerState>(), TEXT("koli_dusurdu")); }
}
void AKDCharacter::ServerWake_Implementation() { SetSleeping(nullptr); }
void AKDCharacter::ServerStopWork_Implementation() { SetWorking(false); }
void AKDCharacter::ServerEndTalk_Implementation(AKDNpc* F) { if (F) { F->EndTalk(this); } }
void AKDCharacter::ServerChoose_Implementation(AKDNpc* F, int32 Choice) { if (F) { F->Choose(*this, Choice); } }

void AKDCharacter::ServerBiz_Implementation(EKDBizCmd Cmd, const FString& Arg, int32 Num)
{
	AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	FString Why;
	if (GS) { GS->Biz->Command(*this, Cmd, Arg.Left(40), Num, Why); }
	if (!Why.IsEmpty()) { ClientTell(Why); }
}

void AKDCharacter::ServerTeam_Implementation(EKDTeamCmd Cmd)
{
	AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	FString Why;
	if (GS) { GS->Team->Command(*this, Cmd, Why); }
	if (!Why.IsEmpty()) { ClientTell(Why); }
}

void AKDCharacter::ServerProduce_Implementation(AKDStation* S, FName Product)
{
	AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	if (!GS || !S || !bWorking || Held || FVector::Dist(S->FocusPoint(), GetPawnViewLocation()) > AKDInteractable::ServerReach) { return; }
	FString Why;
	if (!GS->Biz->StartJob(*S, *this, Product, Why)) { ClientTell(Why); }
}

void AKDCharacter::ServerTake_Implementation(AKDStock* S, FName Item) { if (S && FVector::Dist(S->FocusPoint(), GetPawnViewLocation()) <= AKDInteractable::ServerReach) { S->Give(*this, Item); } }

void AKDCharacter::ServerInstall_Implementation()
{
	AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	if (!GS || IsBusy() || !Held || !Held->IsEquipment()) { return; }
	FString Why;
	GS->Biz->Install(*this, Why);
	if (!Why.IsEmpty()) { ClientTell(Why); }
}

void AKDCharacter::ServerSetLook_Implementation(FKDLook L) { if (AKDPlayerState* PS = GetPlayerState<AKDPlayerState>()) { PS->SetLook(L); } }

void AKDCharacter::ServerSetBusinessName_Implementation(const FString& Name)
{
	AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	FString N = Name.TrimStartAndEnd().Left(24);
	N.ReplaceInline(TEXT("\n"), TEXT(" "));
	const AKDPlayerState* PS = GetPlayerState<AKDPlayerState>();
	if (GS && PS && GS->bLeased && GS->Biz->IsFull(PS->GetPlayerName()) && !N.IsEmpty()) { GS->BusinessName = N; GS->ForceNetUpdate(); }
}

void AKDCharacter::ServerSave_Implementation()
{
	if (AKDGameMode* GM = GetWorld()->GetAuthGameMode<AKDGameMode>()) { GM->SaveGame(); ClientTell(TEXT("Oyun kaydedildi.")); }
}

void AKDCharacter::ServerSkipPhase_Implementation()
{
#if !UE_BUILD_SHIPPING
	if (AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>())
	{
		FKDClock C = GS->GetClock();
		C.SkipPhase();
		GS->SetClock(C);
	}
#endif
}

void AKDCharacter::ServerDevPlace_Implementation(FVector Where, float Yaw)
{
#if !UE_BUILD_SHIPPING
	if (Ride) { return; }
	GetCharacterMovement()->StopMovementImmediately();
	SetActorLocation(Where, false, nullptr, ETeleportType::TeleportPhysics);
	if (APlayerController* PC = GetController<APlayerController>()) { PC->ClientSetRotation(FRotator(0, Yaw, 0)); }
#endif
}

void AKDCharacter::ServerDevWorld_Implementation(float Speed, float RainAmount)
{
#if !UE_BUILD_SHIPPING
	if (AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>())
	{
		if (Speed >= 0.f) { GS->ClockSpeed = FMath::Clamp(Speed, 0.f, 60.f); }
		if (RainAmount > -1.5f) { GS->ForcedRain = FMath::Min(RainAmount, 1.f); }
	}
#endif
}
void AKDCharacter::ServerDevFog_Implementation(float Amount)
{
#if !UE_BUILD_SHIPPING
	if (AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>()) { GS->ForcedFog = FMath::Min(Amount, 1.f); }
#endif
}
void AKDCharacter::ServerDevSky_Implementation(FName State, FName Scene)
{
#if !UE_BUILD_SHIPPING
	AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	if (!State.IsNone()) { GS->ForcedState = State == TEXT("takvim") ? FName() : State; GS->ForcedRain = GS->ForcedFog = -1.f; }
	if (!Scene.IsNone()) { GetWorld()->GetAuthGameMode<AKDGameMode>()->SetScene(Scene); }
#endif
}
void AKDCharacter::KDHava(FName State) { ServerDevSky(State, NAME_None); }
void AKDCharacter::KDSahne(FName Scene) { ServerDevSky(NAME_None, Scene); }
void AKDCharacter::KDKalite(int32 L) { UKDSettings::Get().Quality = FMath::Clamp(L, 0, 3); UKDSettings::Get().Commit(); }
void AKDCharacter::KDSis(float Amount) { ServerDevFog(Amount); }
void AKDCharacter::KDZaman(float Speed) { ServerDevWorld(Speed, -2.f); }
void AKDCharacter::KDYagmur(float Amount) { ServerDevWorld(-1.f, Amount); }

// --- Ekran istekleri

void AKDCharacter::ClientTell_Implementation(const FString& Text)
{
	UE_LOG(LogTemp, Display, TEXT("MESAJ %s"), *Text);
	if (AKDHUD* H = Screen()) { H->Tell(Text); }
}
void AKDCharacter::ClientOpenTalk_Implementation(AKDNpc* F, const FString& Line, const TArray<int32>& Ids, const TArray<FString>& Texts) { if (AKDHUD* H = Screen()) { H->OpenTalk(F, Line, Ids, Texts); } }
void AKDCharacter::ClientCloseTalk_Implementation(AKDNpc* F, const FString& Line) { if (AKDHUD* H = Screen()) { H->CloseTalk(F); } }
void AKDCharacter::ClientOpenWardrobe_Implementation() { if (AKDHUD* H = Screen()) { H->OpenWardrobe(); } }
void AKDCharacter::ClientOpenNaming_Implementation() { if (AKDHUD* H = Screen()) { H->OpenNaming(); } }
void AKDCharacter::ClientOpenStation_Implementation(AKDStation* S) { if (AKDHUD* H = Screen()) { H->OpenStation(S); } }
void AKDCharacter::ClientOpenStock_Implementation(AKDStock* S) { if (AKDHUD* H = Screen()) { H->OpenStock(S); } }
void AKDCharacter::ClientOpenPatrol_Implementation(AKDPatrol* G) { if (AKDHUD* H = Screen()) { H->OpenPatrol(G); } }
void AKDCharacter::ServerAnswer_Implementation(AKDPatrol* G, uint8 Choice) { if (G) { G->Answer(*this, Choice); } }
void AKDCharacter::ClientOpenRepair_Implementation(AKDRepair* R) { if (AKDHUD* H = Screen()) { H->OpenRepair(R); } }
void AKDCharacter::ClientOpenBook_Implementation(bool bBusiness) { if (AKDHUD* H = Screen()) { H->OpenBook(bBusiness); } }
