#include "Work/KDTrade.h"
#include "KDCharacter.h"
#include "KDGameState.h"
#include "KDModels.h"
#include "KDPlayerState.h"
#include "KDRules.h"
#include "Business/KDBizData.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"

namespace
{
	const FKDBizData& Data() { return FKDBizData::Get(); }
	const AKDPlayerState* StateOf(const AKDCharacter& C) { return C.GetPlayerState<AKDPlayerState>(); }
	bool Works(const AKDCharacter& C, FName Job) { const AKDPlayerState* PS = StateOf(C); return PS && PS->Get().bOnShift && PS->Get().JobId() == Job; }
	AKDTray* TrayOf(const AKDCharacter& C) { return Cast<AKDTray>(C.GetHeld()); }
	UTextRenderComponent* AddSign(AActor* A, USceneComponent* Root, const TCHAR* Name, float Size, const FVector& At, float Yaw)
	{
		UTextRenderComponent* T = A->CreateDefaultSubobject<UTextRenderComponent>(Name);
		T->SetupAttachment(Root);
		T->SetWorldSize(Size);
		T->SetHorizontalAlignment(EHTA_Center);
		T->SetVerticalAlignment(EVRTA_TextCenter);
		T->SetRelativeLocationAndRotation(At, FRotator(0, Yaw, 0));
		T->SetTextRenderColor(FColor::FromHex(TEXT("F2E6CF")));
		return T;
	}
	void Write(UTextRenderComponent* T, const FString& S) { if (T->Text.ToString() != S) { T->SetText(FText::FromString(S)); } }
	UStaticMesh* Shape(const TCHAR* Name) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Name, Name)); }
	constexpr float EatSeconds = 15.f, Patience = 150.f, TipSeconds = 45.f;
}

// --- Tabak ve parca

AKDTray::AKDTray()
{
	Letter = 7;
	Bowl = AddMesh(TEXT("Bowl"), false);
	Food = AddMesh(TEXT("Food"), false);
}

bool AKDTray::IsDish() const { return Data().Dish(Item) != nullptr; }
FString AKDTray::NameText() const { const FKDDishDef* D = Data().Dish(Item); const FKDFaultDef* F = Data().Fault(Item); return D ? D->Name : F ? F->Part : Item.ToString(); }

void AKDTray::BeginPlay()
{
	Super::BeginPlay();
	const FKDDishDef* D = Data().Dish(Item);
	for (UTextRenderComponent* L : { LabelA.Get(), LabelB.Get(), LabelTop.Get() }) { L->SetText(FText::FromString(D ? FString() : NameText())); L->SetWorldSize(6.f); }
	if (!D) { Dress(Box, TEXT("SM_Koli"), TEXT("M_Karton")); return; }
	// Tepsi, kase ve yemek: hazir model gelene kadar temel sekiller.
	auto Put = [](UStaticMeshComponent* C, const TCHAR* Mesh, const TCHAR* Mat, const FVector& At, const FVector& Scale)
	{
		C->SetStaticMesh(Shape(Mesh)); C->SetMaterial(0, KDMaterial(Mat)); C->SetRelativeLocation(At); C->SetRelativeScale3D(Scale);
	};
	Put(Box, TEXT("Cube"), TEXT("M_MetalKoyu"), FVector(0, 0, -4), FVector(0.36, 0.46, 0.02));
	Put(Bowl, TEXT("Cylinder"), TEXT("M_TasAcik"), FVector(0, 0, 0), FVector(0.2, 0.2, 0.06));
	Put(Food, TEXT("Cylinder"), *D->Material, FVector(0, 0, 2.5), FVector(0.17, 0.17, 0.02));
}

void AKDTray::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority()) { return; }
	Idle = GetCarrier() ? 0.f : Idle + DeltaSeconds;
	if (Idle > 40.f) { Destroy(); }
}

FString AKDTray::Prompt(const AKDCharacter& Who, bool& bOk) const
{
	bOk = false;
	if (Who.GetHeld() || GetCarrier()) { return FString(); }
	bOk = true;
	return NameText() + TEXT(": al");
}

// --- Mutfak ve parca dolabi

AKDStock::AKDStock() { Sign = AddSign(this, Root, TEXT("Sign"), 14.f, FVector(4, 0, 70), 0.f); }

void AKDStock::BeginPlay()
{
	Super::BeginPlay();
	const bool bFood = Job == KDTrade::Diner;
	Sign->SetText(FText::FromString(bFood ? TEXT("MUTFAK") : TEXT("PARÇA DOLABI")));
	if (!bFood) { Sign->SetRelativeLocation(FVector(34, 0, 205)); Sign->SetWorldSize(18.f); }
}

void AKDStock::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const { Super::GetLifetimeReplicatedProps(OutLifetimeProps); DOREPLIFETIME(AKDStock, Job); }

FString AKDStock::Prompt(const AKDCharacter& Who, bool& bOk) const
{
	bOk = false;
	const bool bFood = Job == KDTrade::Diner;
	if (const AKDTray* T = TrayOf(Who)) { if (T->IsDish() != bFood) { return FString(); } bOk = true; return T->NameText() + TEXT(": geri bırak"); }
	if (Who.GetHeld() || !Works(Who, Job)) { return FString(); }
	bOk = true;
	return bFood ? TEXT("Mutfak: tabak al") : TEXT("Parça dolabı: parça al");
}

void AKDStock::Use(AKDCharacter& Who)
{
	if (TrayOf(Who)) { Who.ConsumeHeld(); return; }
	Who.ClientOpenStock(this);
}

void AKDStock::Give(AKDCharacter& Who, FName Item)
{
	const bool bFood = Job == KDTrade::Diner;
	if (Who.GetHeld() || Who.IsBusy() || !Works(Who, Job) || !(bFood ? Data().Dish(Item) != nullptr : Data().Fault(Item) != nullptr)) { return; }
	const FTransform T(Who.GetActorRotation(), FocusPoint());
	AKDTray* X = GetWorld()->SpawnActorDeferred<AKDTray>(AKDTray::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	X->Item = Item;
	X->FinishSpawning(T);
	X->Use(Who);
}

// --- Masa

AKDTable::AKDTable()
{
	PrimaryActorTick.bCanEverTick = true;
	Top = AddMesh(TEXT("Top"));
	ChairA = AddMesh(TEXT("ChairA"), false); ChairA->SetRelativeLocation(FVector(-85, 0, 0));
	ChairB = AddMesh(TEXT("ChairB"), false); ChairB->SetRelativeLocationAndRotation(FVector(85, 0, 0), FRotator(0, 180, 0));
	Plate = AddMesh(TEXT("Plate"), false); Plate->SetRelativeLocation(FVector(-14, 0, 78)); Plate->SetRelativeScale3D(FVector(0.2, 0.2, 0.05));
	SignA = AddSign(this, Root, TEXT("SignA"), 9.f, FVector(16, 1.6, 84), 90.f);
	SignB = AddSign(this, Root, TEXT("SignB"), 9.f, FVector(16, -1.6, 84), -90.f);
	Card = AddMesh(TEXT("Card"), false); Card->SetRelativeLocation(FVector(16, 0, 84)); Card->SetRelativeScale3D(FVector(0.42, 0.018, 0.13));
	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetRelativeLocationAndRotation(FVector(-85, 0, 0), FRotator(0, -90, 0));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetVisibility(false, true);
	Look = CreateDefaultSubobject<UKDLookComponent>(TEXT("Look"));
	Look->bCovered = true;
}

void AKDTable::BeginPlay()
{
	Super::BeginPlay();
	Dress(Top, TEXT("SM_LokantaMasasi"), TEXT("M_Ahsap"));
	Dress(ChairA, TEXT("SM_Iskemle"), TEXT("M_Ahsap")); Dress(ChairB, TEXT("SM_Iskemle"), TEXT("M_Ahsap"));
	Plate->SetStaticMesh(Shape(TEXT("Cylinder"))); Plate->SetMaterial(0, KDMaterial(TEXT("M_TasAcik")));
	Card->SetStaticMesh(Shape(TEXT("Cube"))); Card->SetMaterial(0, KDMaterial(TEXT("M_MetalKoyu")));
	Look->Setup(Body);
	OnRep_State();
}

void AKDTable::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKDTable, Number); DOREPLIFETIME(AKDTable, State); DOREPLIFETIME(AKDTable, Dish); DOREPLIFETIME(AKDTable, Guest);
}

void AKDTable::Set(EKDTable New) { State = New; Since = 0.f; if (New == EKDTable::Bos) { Dish = NAME_None; TakenBy.Reset(); } OnRep_State(); ForceNetUpdate(); }

void AKDTable::OnRep_State()
{
	if (!HasActorBegunPlay() && !IsActorBeginningPlay()) { return; }
	const bool bSeated = State == EKDTable::Siparis || State == EKDTable::Bekliyor || State == EKDTable::Yiyor;
	if (bSeated && ShownGuest != Guest)
	{
		ShownGuest = Guest;
		FRandomStream R(Guest * 7919 + Number);
		FKDLook L;
		L.Slot = uint8(R.RandRange(4, 8));
		for (const FKDLook::FField& F : FKDLook::Fields()) { L.*F.Value = uint8(R.RandRange(0, F.Options.Num() - 1)); }
		if (L.Body == 1) { L.Beard = 0; }
		L.Clamp();
		Look->Apply(L, EKDOutfit::Kendi);
	}
	Look->Anim.Sit = 1.f; Look->Anim.Eat = State == EKDTable::Yiyor ? 1.f : 0.f; Look->Anim.Seed = float(Guest % 10);
	Body->SetVisibility(bSeated, true);
	Plate->SetVisibility(State == EKDTable::Yiyor || State == EKDTable::Kirli);
	const FString T = FString::Printf(TEXT("MASA %d"), Number) + (State == EKDTable::Siparis ? TEXT(" ?") : TEXT(""));
	Write(SignA, T); Write(SignB, T);
}

void AKDTable::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority()) { return; }
	Since += DeltaSeconds;
	int32 Left = 0;
	const int32 Crew = KDTrade::Crew(*GetWorld(), KDTrade::Diner, Left);
	if (Crew == 0) { if (State != EKDTable::Bos && Since > 4.f) { Set(EKDTable::Bos); } return; }
	if (State == EKDTable::Bos)
	{
		if (Since < 2.f + Number * 1.5f) { return; }
		int32 Open = 0;
		for (TActorIterator<AKDTable> It(GetWorld()); It; ++It) { Open += It->State == EKDTable::Siparis || It->State == EKDTable::Bekliyor; }
		if (Open >= FMath::Min(Left, Crew + 1)) { return; }
		++Guest;
		Dish = Data().Dishes[FMath::RandRange(0, Data().Dishes.Num() - 1)].Id;
		Set(EKDTable::Siparis);
	}
	else if (State == EKDTable::Yiyor && Since > EatSeconds) { Set(EKDTable::Kirli); }
	else if (State == EKDTable::Bekliyor && Since > Patience)
	{
		// Cok bekleyen musteri kalkar, siparisi alana hata yazilir.
		if (AKDPlayerState* PS = TakenBy.Get()) { if (PS->Get().bOnShift) { PS->AddShiftError(); PS->Tell(FString::Printf(TEXT("Masa %d beklemekten bıktı, kalktı. Hata yazıldı."), Number)); } }
		Set(EKDTable::Bos);
	}
}

FString AKDTable::Prompt(const AKDCharacter& Who, bool& bOk) const
{
	bOk = false;
	if (!Works(Who, KDTrade::Diner)) { return FString(); }
	const AKDTray* T = TrayOf(Who);
	const TCHAR* Say = TEXT("");
	switch (State)
	{
	case EKDTable::Siparis: if (Who.GetHeld()) { Say = TEXT("sipariş için önce elini boşalt"); break; } bOk = true; Say = TEXT("sipariş al"); break;
	case EKDTable::Bekliyor: if (!T || !T->IsDish()) { return FString::Printf(TEXT("Masa %d: %s bekliyor"), Number, *Data().Dish(Dish)->Name); } bOk = true; return FString::Printf(TEXT("Masa %d: %s ver"), Number, *T->NameText());
	case EKDTable::Yiyor: Say = TEXT("müşteri yiyor"); break;
	case EKDTable::Kirli: if (Who.GetHeld()) { Say = TEXT("toplamak için önce elini boşalt"); break; } bOk = true; Say = TEXT("boşları topla"); break;
	default: return FString();
	}
	return FString::Printf(TEXT("Masa %d: %s"), Number, Say);
}

void AKDTable::Use(AKDCharacter& Who)
{
	AKDPlayerState* PS = Who.GetPlayerState<AKDPlayerState>();
	if (!PS) { return; }
	if (State == EKDTable::Siparis)
	{
		TakenBy = PS;
		Set(EKDTable::Bekliyor);
		Who.ClientTell(FString::Printf(TEXT("Masa %d: \"%s\""), Number, *Data().Dish(Dish)->Ask));
	}
	else if (State == EKDTable::Kirli) { Set(EKDTable::Bos); }
	else if (AKDTray* T = State == EKDTable::Bekliyor ? TrayOf(Who) : nullptr)
	{
		if (T->Item != Dish)
		{
			const uint32 Bit = 1u << Number;
			const bool bFirst = !(T->Tried & Bit);
			T->Tried |= Bit;
			if (bFirst) { PS->AddShiftError(); }
			Who.ClientTell(FString::Printf(TEXT("Masa %d: \"Ben bunu istemedim.\"%s"), Number, bFirst ? TEXT(" Hata yazıldı.") : TEXT("")));
			return;
		}
		// Sicak giden tabak bahsis getirir.
		if (Since < TipSeconds) { PS->Edit().Tips += Data().Job(KDTrade::Diner).Tip; }
		Who.ConsumeHeld();
		Set(EKDTable::Yiyor);
		UE_LOG(LogTemp, Display, TEXT("SERVIS masa %d, %s"), Number, *PS->GetPlayerName());
		PS->AddShiftTask(KDTrade::Diner);
	}
}

// --- Tamir sehpasi

AKDRepair::AKDRepair()
{
	PrimaryActorTick.bCanEverTick = true;
	NetDormancy = DORM_Awake;
	SetNetUpdateFrequency(5.f);
	Hull = AddMesh(TEXT("Hull")); Dark = AddMesh(TEXT("Dark"), false); Glass = AddMesh(TEXT("Glass"), false);
	SignA = AddSign(this, Root, TEXT("SignA"), 15.f, FVector(0, 2.5, 205), 90.f);
	SignB = AddSign(this, Root, TEXT("SignB"), 15.f, FVector(0, -2.5, 205), -90.f);
	Card = AddMesh(TEXT("Card"), false); Card->SetRelativeLocation(FVector(0, 0, 205)); Card->SetRelativeScale3D(FVector(1.3, 0.03, 0.24));
}

void AKDRepair::BeginPlay()
{
	Super::BeginPlay();
	Card->SetStaticMesh(Shape(TEXT("Cube"))); Card->SetMaterial(0, KDMaterial(TEXT("M_MetalKoyu")));
	if (!bOwnVehicle) { for (USceneComponent* C : { (USceneComponent*)Card, (USceneComponent*)SignA, (USceneComponent*)SignB }) { C->AddRelativeLocation(FVector(0, 50, 25)); } }
	if (!bOwnVehicle) { Hull->SetCollisionEnabled(ECollisionEnabled::NoCollision); return; }
	Dress(Hull, TEXT("SM_TriportorGovde"), TEXT("M_MetalKirmizi"));
	Dress(Dark, TEXT("SM_TriportorKara"), TEXT("M_Lastik"));
	Dress(Glass, TEXT("SM_TriportorCam"), TEXT("M_Cam"));
}

void AKDRepair::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKDRepair, Number); DOREPLIFETIME(AKDRepair, bOwnVehicle); DOREPLIFETIME(AKDRepair, State); DOREPLIFETIME(AKDRepair, Fault);
	DOREPLIFETIME(AKDRepair, Symptom); DOREPLIFETIME(AKDRepair, Progress); DOREPLIFETIME(AKDRepair, Worker);
}

FString AKDRepair::SymptomText() const
{
	const FKDFaultDef* F = Data().Fault(Fault);
	return F && F->Symptoms.Num() ? F->Symptoms[Symptom % F->Symptoms.Num()] : FString();
}

FString AKDRepair::Prompt(const AKDCharacter& Who, bool& bOk) const
{
	bOk = false;
	if (!Works(Who, KDTrade::Garage)) { return FString(); }
	const AKDTray* T = TrayOf(Who);
	const FString N = FString::Printf(TEXT("%d. araç: "), Number);
	switch (State)
	{
	case EKDRepair::Arizali: if (Who.GetHeld()) { return N + TEXT("önce arızayı dinle, elini boşalt"); } bOk = true; return N + TEXT("arızayı dinle");
	case EKDRepair::Dinlendi: if (!T || T->IsDish()) { return N + TEXT("parça dolabından doğru parçayı getir"); } bOk = true; return N + T->NameText() + TEXT(" tak");
	case EKDRepair::Takiliyor:
		if (IsValid(Worker) && Worker != &Who) { return N + TEXT("arkadaşın üzerinde çalışıyor"); }
		if (Who.GetHeld()) { return FString(); }
		bOk = true; return N + FString::Printf(TEXT("işe devam et (%%%d)"), FMath::FloorToInt(Progress * 100.f));
	default: return N + TEXT("yenisi geliyor");
	}
}

void AKDRepair::Use(AKDCharacter& Who)
{
	AKDPlayerState* PS = Who.GetPlayerState<AKDPlayerState>();
	if (!PS) { return; }
	if (State == EKDRepair::Arizali) { State = EKDRepair::Dinlendi; Who.ClientTell(SymptomText()); }
	else if (State == EKDRepair::Dinlendi)
	{
		AKDTray* T = TrayOf(Who);
		if (!T) { return; }
		if (T->Item != Fault)
		{
			const uint32 Bit = 1u << Number;
			const bool bFirst = !(T->Tried & Bit);
			T->Tried |= Bit;
			if (bFirst) { PS->AddShiftError(); }
			Who.ClientTell(FString::Printf(TEXT("Taktın, değişen bir şey yok. Sorun %s değil.%s"), *T->NameText().ToLower(), bFirst ? TEXT(" Hata yazıldı.") : TEXT("")));
			return;
		}
		Who.ConsumeHeld();
		State = EKDRepair::Takiliyor; Progress = 0.f;
	}
	if (State == EKDRepair::Takiliyor) { Worker = &Who; Who.SetWorking(true); Who.ClientOpenRepair(this); }
	ForceNetUpdate();
}

void AKDRepair::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const FString S = State == EKDRepair::Bos ? FString() : State == EKDRepair::Takiliyor ? FString::Printf(TEXT("%d. ARAÇ  %%%d"), Number, FMath::FloorToInt(Progress * 100.f)) : FString::Printf(TEXT("%d. ARAÇ"), Number) + (State == EKDRepair::Arizali ? TEXT(" ?") : TEXT(""));
	Write(SignA, S); Write(SignB, S);
	Card->SetVisibility(!S.IsEmpty());
	if (!HasAuthority()) { return; }
	int32 Left = 0;
	const int32 Crew = KDTrade::Crew(*GetWorld(), KDTrade::Garage, Left);
	Rest += DeltaSeconds;
	if (Crew == 0) { if (State != EKDRepair::Bos) { State = EKDRepair::Bos; Worker = nullptr; Rest = 0.f; } return; }
	if (State == EKDRepair::Bos)
	{
		int32 Open = 0;
		for (TActorIterator<AKDRepair> It(GetWorld()); It; ++It) { Open += It->State != EKDRepair::Bos; }
		if (Rest < 1.f + Number || Open >= FMath::Min(Left, Crew + 1)) { return; }
		// Ust uste ayni ariza gelmez.
		do { Fault = Data().Faults[FMath::RandRange(0, Data().Faults.Num() - 1)].Id; } while (Fault == LastFault && Data().Faults.Num() > 1);
		LastFault = Fault; Symptom = FMath::RandRange(0, 99); State = EKDRepair::Arizali;
		return;
	}
	if (State != EKDRepair::Takiliyor || !Worker) { return; }
	AKDPlayerState* PS = IsValid(Worker) ? Worker->GetPlayerState<AKDPlayerState>() : nullptr;
	if (!PS || !Worker->IsWorking() || !Works(*Worker, KDTrade::Garage) || FVector::Dist2D(Worker->GetActorLocation(), GetActorLocation()) > 320.f) { Worker = nullptr; return; }
	Progress = FMath::Min(1.f, Progress + DeltaSeconds / FMath::Max(1.f, Data().Fault(Fault)->Seconds * Data().TimeFor(UKDRules::Band(PS->GetEnergy()))));
	if (Progress < 1.f) { return; }
	AKDCharacter* By = Worker;
	State = EKDRepair::Bos; Worker = nullptr; Rest = 0.f;
	By->SetWorking(false);
	By->ClientTell(FString::Printf(TEXT("%d. araç çalıştı."), Number));
	UE_LOG(LogTemp, Display, TEXT("TAMIR arac %d, %s"), Number, *PS->GetPlayerName());
	PS->AddShiftTask(KDTrade::Garage);
}

// --- Ortak

void KDTrade::Spawn(UWorld& W)
{
	auto Stock = [&W](FName Job, const FVector& At)
	{
		const FTransform T(FRotator(0, 90, 0), At);
		AKDStock* S = W.SpawnActorDeferred<AKDStock>(AKDStock::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		S->Job = Job; S->FinishSpawning(T);
	};
	Stock(Diner, FVector(6640, -4398, 2));
	Stock(Garage, FVector(4150, -1730, 2));
	// Son masa kaldirimda, sundurmanin altinda. NPC'lerin oturdugu masalara dokunulmaz.
	const FVector Tables[] = { FVector(6050, -3905, 2), FVector(6900, -3905, 2), FVector(7245, -4130, 2), FVector(7040, -3735, 5) };
	int32 i = 0;
	for (const FVector& At : Tables)
	{
		const FTransform T(FRotator::ZeroRotator, At);
		AKDTable* X = W.SpawnActorDeferred<AKDTable>(AKDTable::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		X->Number = ++i; X->FinishSpawning(T);
	}
	const FVector Bays[] = { FVector(3430, -900, 2), FVector(3960, -1080, 2) };
	i = 0;
	for (const FVector& At : Bays)
	{
		const FTransform T(FRotator(0, i ? -90 : 0, 0), At);
		AKDRepair* X = W.SpawnActorDeferred<AKDRepair>(AKDRepair::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		X->bOwnVehicle = i > 0; X->Number = ++i; X->FinishSpawning(T);
	}
}

int32 KDTrade::Crew(const UWorld& W, FName Job, int32& Left)
{
	int32 N = 0;
	Left = 0;
	const AGameStateBase* GS = W.GetGameState();
	if (!GS) { return 0; }
	for (const APlayerState* P : GS->PlayerArray)
	{
		const AKDPlayerState* PS = Cast<AKDPlayerState>(P);
		if (PS && PS->GetPawn() && PS->Get().bOnShift && PS->Get().JobId() == Job) { ++N; Left += FMath::Max(0, PS->Get().ShiftTarget - PS->Get().ShiftDone); }
	}
	return N;
}

FString KDTrade::TaskText(const UWorld& W, const AKDPlayerState& PS)
{
	const FKDRecord& D = PS.Get();
	const FKDJobDef& J = Data().Job(D.JobId());
	const FKDTrade* Tr = D.FindTrade(J.Id);
	const int32 Rank = Tr ? Tr->Rank : 0;
	FString T = FString::Printf(TEXT("%s vardiyası: %s\n%d / %d %s   ·   hata %d"), *J.Name, *J.Hint, D.ShiftDone, D.ShiftTarget, *J.Unit, D.ShiftErrors);
	if (J.Id == Garage)
	{
		for (TActorIterator<AKDRepair> It(&W); It; ++It)
		{
			if (It->State == EKDRepair::Arizali) { T += FString::Printf(TEXT("\n%d. araç: arızası dinlenmedi"), It->Number); }
			if (It->State != EKDRepair::Dinlendi) { continue; }
			T += FString::Printf(TEXT("\n%d. araç: %s"), It->Number, *It->SymptomText());
			// Kalfa kulaktan tanir.
			if (Rank >= 1) { T += FString::Printf(TEXT("\n   Tahminin: %s"), *Data().Fault(It->Fault)->Part); }
		}
		return T;
	}
	if (D.Tips > 0) { T += FString::Printf(TEXT("   ·   bahşiş %d"), D.Tips); }
	for (TActorIterator<AKDTable> It(&W); It; ++It)
	{
		if (It->State == EKDTable::Siparis) { T += FString::Printf(TEXT("\nMasa %d: sipariş verecek"), It->Number); }
		if (It->State == EKDTable::Bekliyor) { T += FString::Printf(TEXT("\nMasa %d: %s"), It->Number, *Data().Dish(It->Dish)->Name); }
		if (It->State == EKDTable::Kirli) { T += FString::Printf(TEXT("\nMasa %d: toplanacak"), It->Number); }
	}
	return T;
}
