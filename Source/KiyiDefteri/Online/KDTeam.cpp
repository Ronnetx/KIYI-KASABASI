#include "Online/KDTeam.h"
#include "KDCharacter.h"
#include "KDGameState.h"
#include "KDPlayerState.h"
#include "KDRules.h"
#include "Business/KDBizData.h"
#include "Business/KDMoney.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"

UKDTeamComponent::UKDTeamComponent() { SetIsReplicatedByDefault(true); PrimaryComponentTick.bCanEverTick = true; }

void UKDTeamComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UKDTeamComponent, bActive);
	DOREPLIFETIME(UKDTeamComponent, Target);
	DOREPLIFETIME(UKDTeamComponent, Loaded);
	DOREPLIFETIME(UKDTeamComponent, DoneDay);
	DOREPLIFETIME(UKDTeamComponent, Crew);
}

AKDGameState* UKDTeamComponent::State() const { return CastChecked<AKDGameState>(GetOwner()); }
AKDDock* UKDTeamComponent::Dock() const { for (TActorIterator<AKDDock> It(GetWorld()); It; ++It) { return *It; } return nullptr; }
void UKDTeamComponent::Say(const FString& Text) const { for (APlayerState* P : State()->PlayerArray) { if (const AKDPlayerState* PS = Cast<AKDPlayerState>(P)) { PS->Tell(Text); } } }

int32 UKDTeamComponent::WantFor(int32 Players) const
{
	const UKDRules& R = UKDRules::Get();
	const AKDDock* D = Dock();
	return FMath::Clamp(Players * R.TeamLoadsPerPlayer, 1, D ? D->Capacity() : 8);
}

int32 UKDTeamComponent::Waiting() const
{
	int32 N = 0;
	for (TActorIterator<AKDCrate> It(GetWorld()); It; ++It) { N += It->Letter < 4 && It->GetShelf() && !It->IsSealed(); }
	return N;
}

int32 UKDTeamComponent::Sealed() const
{
	int32 N = 0;
	for (TActorIterator<AKDCrate> It(GetWorld()); It; ++It) { N += It->IsSealed(); }
	return N;
}

FString UKDTeamComponent::TaskText() const
{
	if (!bActive) { return FString(); }
	const int32 S = Sealed();
	return FString::Printf(TEXT("Ortak sevkiyat: %d / %d yük\n  rafta fiş bekleyen %d  ·  fişi yazılan %d\n  Rafa koy → tezgâhta fiş yaz → raftan al → yükleme alanı"), Loaded, Target, Waiting(), FMath::Max(0, S - Loaded));
}

FString UKDTeamComponent::BenchText() const
{
	const AKDGameState* GS = State();
	const UKDRules& R = UKDRules::Get();
	const FKDClock C = GS->GetClock();
	if (!bActive)
	{
		if (DoneDay == C.Day) { return TEXT("Bugünkü ortak sevkiyat bitti"); }
		if ((C.Day - 1) % 7 == 6) { return TEXT("Pazar günü sevkiyat yok"); }
		if (C.Minute >= R.TeamCloses) { return TEXT("Sevkiyat için geç oldu, yarın gel"); }
		return FString::Printf(TEXT("Ortak sevkiyatı başlat: %d yük, kişi başı %d lira"), WantFor(GS->PlayerArray.Num()), R.TeamPay * R.TeamLoadsPerPlayer);
	}
	if (Sealed() >= Target) { return TEXT("Bütün fişler yazıldı, kolileri yükleme alanına taşıyın"); }
	return Waiting() > 0 ? FString::Printf(TEXT("Sevk fişi yaz (rafta %d koli bekliyor)"), Waiting()) : FString(TEXT("Rafta koli yok. Önce yerdeki kolileri rafa koyun"));
}

bool UKDTeamComponent::Command(AKDCharacter& Who, EKDTeamCmd Cmd, FString& Why)
{
	AKDGameState* GS = State();
	AKDPlayerState* PS = Who.GetPlayerState<AKDPlayerState>();
	const FKDClock C = GS->GetClock();
	if (!PS || !Who.IsWorking() || Who.GetHeld()) { return false; }
	bool bAtBench = false;
	for (TActorIterator<AKDBench> It(GetWorld()); It; ++It) { bAtBench |= !It->bBusiness && It->GetUser() == &Who; }
	if (!bAtBench) { Why = TEXT("Bunun için depodaki tezgâhta olmalısın."); return false; }
	if (Cmd == EKDTeamCmd::Baslat)
	{
		if (bActive) { return true; }
		if (DoneDay == C.Day || (C.Day - 1) % 7 == 6 || C.Minute >= UKDRules::Get().TeamCloses || C.Minute < UKDRules::Get().ShiftOpens) { Why = BenchText(); return false; }
		bActive = true; Loaded = 0; Crew.Reset(); Target = WantFor(GS->PlayerArray.Num());
		Say(FString::Printf(TEXT("%s ortak sevkiyatı başlattı: %d yük."), *PS->GetPlayerName(), Target));
		UE_LOG(LogTemp, Display, TEXT("SEVKIYAT basladi, hedef %d"), Target);
		GS->ForceNetUpdate();
		return true;
	}
	if (!bActive) { return false; }
	if (Jobs.ContainsByPredicate([&](const FJob& J) { return J.Who.Get() == &Who; })) { return true; }
	if (Sealed() + Jobs.Num() >= Target) { Why = TEXT("Bütün fişler yazıldı."); return false; }
	for (TActorIterator<AKDCrate> It(GetWorld()); It; ++It)
	{
		AKDCrate* Box = *It;
		if (Box->Letter > 3 || !Box->GetShelf() || Box->IsSealed() || Jobs.ContainsByPredicate([Box](const FJob& J) { return J.Box.Get() == Box; })) { continue; }
		FJob& J = Jobs.AddDefaulted_GetRef();
		J.Who = &Who; J.Box = Box;
		J.Left = UKDRules::Get().TeamSealSeconds * FKDBizData::Get().TimeFor(UKDRules::Band(PS->GetEnergy()));
		Why = TEXT("Sevk fişi yazılıyor...");
		return true;
	}
	Why = TEXT("Rafta fiş bekleyen koli yok.");
	return false;
}

void UKDTeamComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Fn)
{
	Super::TickComponent(DeltaTime, TickType, Fn);
	if (!GetOwner()->HasAuthority()) { return; }
	for (int32 i = Jobs.Num() - 1; i >= 0; --i)
	{
		FJob& J = Jobs[i];
		AKDCharacter* Who = J.Who.Get();
		AKDCrate* Box = J.Box.Get();
		// Tezgahtan kalkan ya da oyundan ayrilan isi birakir, koli baskasina kalir.
		if (!bActive || !Who || !Box || !Who->IsWorking() || !Box->GetShelf()) { Jobs.RemoveAt(i); continue; }
		if ((J.Left -= DeltaTime) > 0.f) { continue; }
		Box->SetSealed(true);
		AddCrew(Who->GetPlayerState<AKDPlayerState>());
		Who->ClientTell(FString::Printf(TEXT("Fiş yazıldı: raf %s'daki sevk kolisi hazır."), Box->LetterText()));
		Jobs.RemoveAt(i);
		GetOwner()->ForceNetUpdate();
	}
}

void UKDTeamComponent::AddCrew(const AKDPlayerState* PS) { if (bActive && PS) { Crew.AddUnique(PS->GetPlayerName()); } }

void UKDTeamComponent::OnLoaded(AKDPlayerState* PS)
{
	if (!bActive) { return; }
	AddCrew(PS);
	++Loaded;
	UE_LOG(LogTemp, Display, TEXT("SEVKIYAT yuk %d / %d"), Loaded, Target);
	if (Loaded >= Target) { Finish(true, State()->GetClock().Day); }
	GetOwner()->ForceNetUpdate();
}

void UKDTeamComponent::OnPlayers()
{
	if (!bActive) { return; }
	const int32 Want = WantFor(FMath::Max(1, State()->PlayerArray.Num()));
	const int32 Old = Target;
	// Is ilerledikten sonra gelen oyuncu hedefi buyutmez, giden oyuncu her zaman kucultur.
	if (Want < Target) { Target = FMath::Max3(Want, Loaded, 1); } else if (Loaded == 0) { Target = Want; }
	if (Target != Old) { Say(FString::Printf(TEXT("Oyuncu sayısı değişti, sevkiyat hedefi %d yük."), Target)); UE_LOG(LogTemp, Display, TEXT("SEVKIYAT hedef %d -> %d"), Old, Target); }
	if (Loaded >= Target) { Finish(true, State()->GetClock().Day); }
	GetOwner()->ForceNetUpdate();
}

void UKDTeamComponent::Finish(bool bAll, int32 Day)
{
	AKDGameState* GS = State();
	bActive = false;
	DoneDay = Day;
	Jobs.Reset();
	TArray<AKDPlayerState*> Paid;
	for (APlayerState* P : GS->PlayerArray) { AKDPlayerState* PS = Cast<AKDPlayerState>(P); if (PS && Crew.Contains(PS->GetPlayerName())) { Paid.Add(PS); } }
	const int32 Total = UKDRules::Get().TeamPay * Loaded;
	const int32 Each = Paid.IsEmpty() ? 0 : Total / Paid.Num();
	for (AKDPlayerState* PS : Paid)
	{
		const bool bOk = PS->ChangeMoney(Each, TEXT("ortak sevkiyat"), EKDMoney::Gorev, FString::Printf(TEXT("sevkiyat:%s:%d"), *PS->GetPlayerName(), DoneDay));
		if (bOk) { PS->Tell(FString::Printf(TEXT("%s %d yük, payın %d lira."), bAll ? TEXT("Sevkiyat tamam:") : TEXT("Sevkiyat yarım kaldı:"), Loaded, Each)); }
	}
	UE_LOG(LogTemp, Display, TEXT("SEVKIYAT bitti: %d yuk, %d kisi, kisi basi %d"), Loaded, Paid.Num(), Each);
}

void UKDTeamComponent::CloseDay(int32 Day)
{
	if (bActive) { Finish(false, Day); }
	Loaded = 0;
	GetOwner()->ForceNetUpdate();
}

// --- Yukleme alani

AKDDock::AKDDock() { Letter = 6; Sign->SetRelativeLocation(FVector(-72, 0, 165)); Sign->SetWorldSize(24.f); }
void AKDDock::OnConstruction(const FTransform& T) { Super::OnConstruction(T); Dress(Frame, TEXT("SM_Palet"), TEXT("M_AhsapGri")); }
void AKDDock::Relabel() { Sign->SetText(FText::FromString(TEXT("YÜKLEME ALANI"))); }

FTransform AKDDock::SlotAt(int32 i) const
{
	const FVector Local((i & 1 ? 21.f : -21.f), (i & 2 ? 26.f : -26.f), 15.f + AKDCrate::HalfZ + (i / 4) * (AKDCrate::HalfZ * 2.f + 1.f));
	return FTransform(GetActorRotation(), GetActorTransform().TransformPosition(Local));
}

FString AKDDock::Prompt(const AKDCharacter& Who, bool& bOk) const
{
	bOk = false;
	const AKDCrate* C = Who.GetHeld();
	const AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	if (!C || !GS || C->Letter > 3) { return FString(); }
	if (!GS->Team->bActive) { return TEXT("Yükleme alanı: şu an sevkiyat yok"); }
	if (!C->IsSealed()) { return TEXT("Yükleme alanı: önce rafa koyulup fişi yazılmalı"); }
	bOk = FreeSlot() != INDEX_NONE;
	return bOk ? FString::Printf(TEXT("Yükleme alanı: koliyi koy (%d / %d)"), GS->Team->Loaded, GS->Team->Target) : FString(TEXT("Yükleme alanı dolu"));
}

void AKDDock::Use(AKDCharacter& Who)
{
	AKDPlayerState* PS = Who.GetPlayerState<AKDPlayerState>();
	const int32 Slot = FreeSlot();
	if (!PS || Slot == INDEX_NONE) { return; }
	Who.PlaceOnShelf(*this, Slot);
	GetWorld()->GetGameState<AKDGameState>()->Team->OnLoaded(PS);
}
