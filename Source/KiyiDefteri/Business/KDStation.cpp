#include "Business/KDStation.h"
#include "Business/KDBusiness.h"
#include "KDCharacter.h"
#include "KDGameState.h"
#include "KDPlayerState.h"
#include "KDRules.h"
#include "NPC/KDNpc.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

namespace { UKDBusinessComponent* BizOf(const AActor* A) { const AKDGameState* GS = A->GetWorld()->GetGameState<AKDGameState>(); return GS ? GS->Biz : nullptr; } }

AKDStation::AKDStation()
{
	PrimaryActorTick.bCanEverTick = true;
	// Uretim yuzdesi surekli degisir.
	NetDormancy = DORM_Awake;
	SetNetUpdateFrequency(5.f);
	Body = AddMesh(TEXT("Body"));
	Sign = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Sign"));
	Sign->SetupAttachment(Root);
	Sign->SetWorldSize(11.f);
	Sign->SetHorizontalAlignment(EHTA_Center);
	Sign->SetVerticalAlignment(EVRTA_TextCenter);
	Sign->SetRelativeLocation(FVector(38, 0, 78));
	Sign->SetTextRenderColor(FColor::FromHex(TEXT("F2E6CF")));
}

void AKDStation::BeginPlay()
{
	Super::BeginPlay();
	if (const FKDEquipDef* D = FKDBizData::Get().Equip(Equip)) { Dress(Body, *D->Model, *D->Material); }
}

void AKDStation::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKDStation, Equip);
	DOREPLIFETIME(AKDStation, Serial);
	DOREPLIFETIME(AKDStation, Product);
	DOREPLIFETIME(AKDStation, Progress);
	DOREPLIFETIME(AKDStation, Worker);
	DOREPLIFETIME(AKDStation, Output);
}

AKDCrate* AKDStation::GetOutput() const
{
	return IsValid(Output) && !Output->GetCarrier() && !Output->GetShelf() && FVector::Dist2D(Output->GetActorLocation(), GetActorLocation()) < 90.f ? Output.Get() : nullptr;
}

bool AKDStation::IsFree() const { const FKDEquipDef* D = FKDBizData::Get().Equip(Equip); return D && D->Station && Product.IsNone() && !IsValid(Worker) && !GetOutput(); }

FString AKDStation::Prompt(const AKDCharacter& Who, bool& bOk) const
{
	bOk = false;
	const FKDBizData& Data = FKDBizData::Get();
	const FKDEquipDef* D = Data.Equip(Equip);
	if (!D) { return FString(); }
	if (!D->Station) { return Who.GetHeld() ? FString() : FString::Printf(TEXT("%s: %s"), *D->Name, *D->Use); }
	// Ustunde paket varken paketin kendisi hedef alinir.
	if (GetOutput()) { return FString(); }
	if (Who.GetHeld()) { return FString::Printf(TEXT("%s: önce elindekini rafa koy"), *D->Name); }
	if (IsValid(Worker) && Worker != &Who)
	{
		const AKDNpc* N = Cast<AKDNpc>(Worker);
		return FString::Printf(TEXT("%s: %s çalışıyor"), *D->Name, N && N->GetDef() ? *N->GetDef()->Name : Worker->GetPlayerState() ? *Worker->GetPlayerState()->GetPlayerName() : TEXT("başkası"));
	}
	bOk = true;
	return Product.IsNone() ? D->Name + TEXT(": paket hazırla") : FString::Printf(TEXT("%s: işe devam et (%s, %%%d)"), *D->Name, *Data.ItemName(Product), FMath::FloorToInt(Progress * 100.f));
}

void AKDStation::Use(AKDCharacter& Who)
{
	if (!Product.IsNone()) { Worker = &Who; ForceNetUpdate(); }
	Who.SetWorking(true);
	Who.ClientOpenStation(this);
}

void AKDStation::Begin(ACharacter& Who, FName InProduct)
{
	Worker = &Who; Product = InProduct; Progress = 0.f; Quality = 0.f; Output = nullptr;
	ForceNetUpdate();
}

void AKDStation::Leave(const ACharacter* Who)
{
	if (Worker != Who) { return; }
	Worker = nullptr;
	ForceNetUpdate();
}

void AKDStation::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const FKDBizData& Data = FKDBizData::Get();
	const FKDProductDef* P = Data.Product(Product);
	const FString Text = P ? FString::Printf(TEXT("%s %%%d"), *P->Name, FMath::FloorToInt(Progress * 100.f)) : FString();
	if (Sign->Text.ToString() != Text) { Sign->SetText(FText::FromString(Text)); }
	UKDBusinessComponent* Biz = BizOf(this);
	if (!HasAuthority() || !P || !Biz) { return; }
	if (!IsValid(Worker) || FVector::Dist2D(Worker->GetActorLocation(), GetActorLocation()) > 260.f) { if (Worker) { Worker = nullptr; } return; }

	// Hiz ve kalite, basindakinin yorgunlugundan ve deneyiminden gelir.
	float Time = P->Seconds * Data.Level(Biz->Level).Speed;
	int32 Q = P->Quality;
	for (const FKDEquipDef& E : Data.Equipment) { if (E.Quality && Biz->HasEquipment(E.Id)) { Q += E.Quality; } }
	if (const AKDNpc* N = Cast<AKDNpc>(Worker))
	{
		const FKDEmployee* E = static_cast<const UKDBusinessComponent*>(Biz)->Employee(N->Id);
		if (!E || !N->GetDef()) { Worker = nullptr; return; }
		Time *= E->TimeMul(N->GetDef()->Traits.Diligence);
		Q += E->QualityBonus(N->GetDef()->Traits.Diligence);
	}
	else if (const AKDPlayerState* PS = Worker->GetPlayerState<AKDPlayerState>())
	{
		const int32 Band = UKDRules::Band(PS->GetEnergy());
		Time *= Data.TimeFor(Band);
		Q += Data.QualityFor(Band);
	}
	const float Step = FMath::Min(1.f - Progress, DeltaSeconds / FMath::Max(1.f, Time));
	Progress += Step;
	Quality += Step * FMath::Clamp(Q, 0, 100);
	if (Progress >= 0.9999f) { Finish(); }
}

void AKDStation::Finish()
{
	UKDBusinessComponent* Biz = BizOf(this);
	const FName Done = Product;
	ACharacter* By = Worker;
	Product = NAME_None; Progress = 0.f; Worker = nullptr;
	Output = Biz->SpawnCrate(Done, 1, FMath::RoundToInt(Quality), true, GetActorTransform().TransformPosition(FVector(0, 0, 88.f + AKDCrate::HalfZ)), GetActorRotation().Yaw + 180.f);
	UE_LOG(LogTemp, Display, TEXT("URETIM %s bitti, kalite %.0f, yapan %s"), *Done.ToString(), Quality, *GetNameSafe(By));
	if (AKDCharacter* C = Cast<AKDCharacter>(By)) { C->SetWorking(false); C->ClientTell(FString::Printf(TEXT("%s hazır, kalite %.0f. Masadan al."), *FKDBizData::Get().ItemName(Done), Quality)); }
	if (const AKDNpc* N = Cast<AKDNpc>(By)) { if (FKDEmployee* E = Biz->Employee(N->Id)) { ++E->Exp; E->Fatigue = FMath::Min(100.f, E->Fatigue + 14.f); } }
	Biz->Touch();
	ForceNetUpdate();
}
