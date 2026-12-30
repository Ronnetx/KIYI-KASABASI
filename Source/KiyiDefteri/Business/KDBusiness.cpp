#include "Business/KDBusiness.h"
#include "Work/KDTrike.h"
#include "Business/KDEconomy.h"
#include "Business/KDStation.h"
#include "KDCharacter.h"
#include "KDGameMode.h"
#include "KDModels.h"
#include "KDPlayerState.h"
#include "KDProps.h"
#include "KDRules.h"
#include "NPC/KDNpc.h"
#include "NPC/KDNpcDirector.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"

namespace
{
	FVector ToWorld(double X, double Y, double Z) { return FVector(X * 100, -Y * 100, Z * 100); }
	int32 SerialOf(const AActor* A) { if (const AKDStation* S = Cast<AKDStation>(A)) { return S->Serial; } const AKDShelf* H = Cast<AKDShelf>(A); return H ? H->Serial : 0; }
	AKDPlayerState* Online(const AKDGameState& GS, const FString& Name) { for (APlayerState* P : GS.PlayerArray) { if (P && P->GetPlayerName() == Name) { return Cast<AKDPlayerState>(P); } } return nullptr; }
}

UKDBusinessComponent::UKDBusinessComponent() { SetIsReplicatedByDefault(true); }

void UKDBusinessComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UKDBusinessComponent, Id);
	DOREPLIFETIME(UKDBusinessComponent, Level);
	DOREPLIFETIME(UKDBusinessComponent, Founder);
	DOREPLIFETIME(UKDBusinessComponent, Partners);
	DOREPLIFETIME(UKDBusinessComponent, LeaseDay);
	DOREPLIFETIME(UKDBusinessComponent, Debt);
	DOREPLIFETIME(UKDBusinessComponent, Orders);
	DOREPLIFETIME(UKDBusinessComponent, Staff);
	DOREPLIFETIME(UKDBusinessComponent, Kept);
	DOREPLIFETIME(UKDBusinessComponent, Revision);
}

AKDGameState* UKDBusinessComponent::State() const { return CastChecked<AKDGameState>(GetOwner()); }
UKDEconomyComponent* UKDBusinessComponent::Money() const { return State()->Eco; }
void UKDBusinessComponent::Touch() { ++Revision; State()->ForceNetUpdate(); }
void UKDBusinessComponent::BeginPlay() { Super::BeginPlay(); OnRep_Level(); }
bool UKDBusinessComponent::IsInsideShop(const FVector& P) { return P.X > 7000 && P.X < 8400 && -P.Y > 400 && -P.Y < 2700; }

// --- Ortaklik

void UKDBusinessComponent::Open()
{
	AKDGameState* GS = State();
	GS->bLeased = true;
	Id = FGuid::NewGuid();
	Level = 1;
	LeaseDay = GS->GetClock().Day;
	int32 Most = -1;
	for (APlayerState* P : GS->PlayerArray)
	{
		const AKDPlayerState* PS = Cast<AKDPlayerState>(P);
		if (!PS) { continue; }
		AddPartner(PS->GetPlayerName());
		if (PS->Get().DepositShare > Most) { Most = PS->Get().DepositShare; Founder = PS->GetPlayerName(); }
	}
	OnRep_Level();
	Touch();
	UE_LOG(LogTemp, Display, TEXT("ISLETME acildi: kurucu %s, %d ortak"), *Founder, Partners.Num());
}

void UKDBusinessComponent::AddPartner(const FString& Name)
{
	if (Partners.ContainsByPredicate([&](const FKDPartner& P) { return P.Name == Name; })) { return; }
	FKDPartner& P = Partners.AddDefaulted_GetRef();
	P.Name = Name;
	Touch();
}

bool UKDBusinessComponent::IsFull(const FString& Name) const
{
	const FKDPartner* P = Partners.FindByPredicate([&](const FKDPartner& X) { return X.Name == Name; });
	return P && P->Role == EKDRole::Tam;
}

const TCHAR* UKDBusinessComponent::RoleName(EKDRole R)
{
	static const TCHAR* N[] = { TEXT("tam yetkili"), TEXT("yönetici: ekipman ve çalışan"), TEXT("satın almacı: ekipman"), TEXT("çalışır, para yönetmez") };
	return N[FMath::Clamp(int32(R), 0, 3)];
}

bool UKDBusinessComponent::Can(const FString& Name, EKDBizCmd Cmd) const
{
	const FKDPartner* P = Partners.FindByPredicate([&](const FKDPartner& X) { return X.Name == Name; });
	if (!P) { return false; }
	switch (Cmd)
	{
	case EKDBizCmd::Yatir: case EKDBizCmd::Malzeme: case EKDBizCmd::Siparis: return true;
	case EKDBizCmd::Ekipman: case EKDBizCmd::Sok: return P->Role <= EKDRole::Satinalma;
	case EKDBizCmd::Gorev: case EKDBizCmd::Cikar: return P->Role <= EKDRole::Yonetici;
	case EKDBizCmd::Yetki: return Name == Founder;
	default: return P->Role == EKDRole::Tam;
	}
}

bool UKDBusinessComponent::Command(AKDCharacter& Who, EKDBizCmd Cmd, const FString& Arg, int32 Num, FString& Why)
{
	AKDGameState* GS = State();
	AKDPlayerState* PS = Who.GetPlayerState<AKDPlayerState>();
	if (!PS || !GS->bLeased || !Who.IsWorking() || !IsInsideShop(Who.GetActorLocation())) { Why = TEXT("Bunun için Depo 7'deki tezgâhta olmalısın."); return false; }
	if (!Can(PS->GetPlayerName(), Cmd)) { Why = Cmd == EKDBizCmd::Yetki ? TEXT("Yetkiyi yalnızca kurucu değiştirir.") : TEXT("Buna yetkin yok. Kurucu yetki verebilir."); return false; }
	bool bOk = false;
	switch (Cmd)
	{
	case EKDBizCmd::Yatir:
		bOk = Num > 0 && Money()->Transfer(*PS, Num);
		Why = bOk ? FString::Printf(TEXT("Şirkete %d lira yatırdın."), Num) : TEXT("Üzerinde o kadar para yok.");
		break;
	case EKDBizCmd::Bolus:
	{
		// Kasa her zaman oyundaki herkese esit bolunur, kimse tek basina bosaltamaz.
		const int32 N = GS->PlayerArray.Num(), Each = N ? GS->Till / N : 0;
		if (Debt > 0) { Why = TEXT("Önce şirketin borcu kapanmalı."); break; }
		if (Each <= 0) { Why = TEXT("Bölüşecek para yok."); break; }
		for (APlayerState* P : GS->PlayerArray)
		{
			AKDPlayerState* O = Cast<AKDPlayerState>(P);
			if (O && Money()->Transfer(*O, -Each)) { O->Tell(FString::Printf(TEXT("Şirket kasasından payına %d lira düştü."), Each)); }
		}
		bOk = true;
		break;
	}
	case EKDBizCmd::Malzeme: bOk = BuyMaterial(*Arg, Why); break;
	case EKDBizCmd::Ekipman: bOk = BuyEquipment(*Arg, Why); break;
	case EKDBizCmd::Sok: bOk = Uninstall(Num, Why); break;
	case EKDBizCmd::Siparis:
	{
		// Telefonla siparis: yalnizca daha once zamaninda teslim aldigin musteriler arar.
		const FKDBizOrderDef* D = FKDBizData::Get().Order(*Arg);
		if (D && KeptBy(D->Customer) < 1) { Why = TEXT("İlk siparişi yüz yüze konuşman gerek."); break; }
		bOk = TakeOrder(*PS, *Arg, Why);
		break;
	}
	case EKDBizCmd::Gelistir: bOk = Upgrade(Why); break;
	case EKDBizCmd::Gorev:
		if (FKDEmployee* E = Employee(FName(*Arg))) { E->Duty = FMath::Clamp(Num, 0, FKDBizData::Get().Products.Num() + 1); Why = TEXT("Yeni görevi: ") + DutyName(E->Duty); bOk = true; }
		break;
	case EKDBizCmd::Cikar: if (Employee(FName(*Arg))) { Fire(*Arg); Why = TEXT("İşten çıkarıldı."); bOk = true; } break;
	case EKDBizCmd::Yetki:
		if (Arg == Founder) { Why = TEXT("Yetkiyi yalnızca kurucu değiştirir."); break; }
		if (FKDPartner* P = Partners.FindByPredicate([&](const FKDPartner& X) { return X.Name == Arg; })) { P->Role = Num > 0 ? EKDRole(FMath::Clamp(Num - 1, 0, 3)) : EKDRole((int32(P->Role) + 1) % 4); P->bFull = P->Role == EKDRole::Tam; Why = FString::Printf(TEXT("%s artık %s."), *Arg, RoleName(P->Role)); bOk = true; }
		break;
	}
	if (bOk) { Touch(); }
	return bOk;
}

// --- Malzeme ve uretim

TArray<AKDCrate*> UKDBusinessComponent::Crates() const
{
	TArray<AKDCrate*> A;
	for (TActorIterator<AKDCrate> It(GetWorld()); It; ++It) { if (It->Letter == 4 && IsValid(*It) && !It->Item.IsNone()) { A.Add(*It); } }
	return A;
}

int32 UKDBusinessComponent::Stock(FName Material) const
{
	int32 N = 0;
	for (const AKDCrate* C : Crates()) { if (C->Item == Material && C->GetShelf() && C->GetShelf()->Letter == 4) { N += C->Units; } }
	return N;
}

int32 UKDBusinessComponent::ReadyPackages(FName Product) const
{
	int32 N = 0;
	for (const AKDCrate* C : Crates()) { N += C->IsPacked() && C->Item == Product; }
	return N;
}

FString UKDBusinessComponent::WhyNot(FName Product) const
{
	const FKDBizData& Data = FKDBizData::Get();
	const FKDProductDef* P = Data.Product(Product);
	if (!P) { return TEXT("Böyle bir paket yok."); }
	if (!P->Equipment.IsNone() && !HasEquipment(P->Equipment)) { return FString::Printf(TEXT("Eksik ekipman: %s"), *Data.ItemName(P->Equipment)); }
	FString T;
	for (const FKDNeed& N : P->Materials)
	{
		const int32 Have = Stock(N.Id);
		if (Have < N.Count) { T += FString::Printf(TEXT("%s%s (gereken %d, rafta %d)"), T.IsEmpty() ? TEXT("Eksik malzeme: ") : TEXT(", "), *Data.ItemName(N.Id), N.Count, Have); }
	}
	return T;
}

bool UKDBusinessComponent::StartJob(AKDStation& At, ACharacter& Worker, FName Product, FString& Why)
{
	if (!At.IsFree()) { Why = TEXT("Masa dolu."); return false; }
	Why = WhyNot(Product);
	if (!Why.IsEmpty()) { return false; }
	// Sunucu istekleri tek tek isler: iki oyuncu ayni anda basarsa ikincisi dusulmus stogu gorur.
	TArray<AKDCrate*> All = Crates();
	All.Sort([](const AKDCrate& A, const AKDCrate& B) { return A.Units < B.Units; });
	for (const FKDNeed& N : FKDBizData::Get().Product(Product)->Materials)
	{
		int32 Left = N.Count;
		for (AKDCrate* C : All)
		{
			if (Left <= 0) { break; }
			if (C->Item != N.Id || !C->GetShelf() || C->GetShelf()->Letter != 4 || C->Units <= 0) { continue; }
			const int32 Take = FMath::Min(Left, C->Units);
			C->Units -= Take; Left -= Take; C->ForceNetUpdate();
			C->ForceNetUpdate();
		}
	}
	for (AKDCrate* C : All) { if (!C->IsPacked() && C->Units <= 0) { C->Destroy(); } }
	At.Begin(Worker, Product);
	UE_LOG(LogTemp, Display, TEXT("URETIM %s basladi, yapan %s"), *Product.ToString(), *Worker.GetName());
	Touch();
	return true;
}

AKDCrate* UKDBusinessComponent::SpawnCrate(FName Item, int32 Units, int32 Quality, bool bPacked, const FVector& Where, float Yaw)
{
	const FTransform T(FRotator(0, Yaw, 0), Where);
	AKDCrate* C = GetWorld()->SpawnActorDeferred<AKDCrate>(AKDCrate::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	C->Letter = 4; C->Item = Item; C->Units = Units; C->Quality = Quality; C->SetPacked(bPacked);
	C->FinishSpawning(T);
	return C;
}

bool UKDBusinessComponent::DropSpot(FVector& Out) const
{
	// Teslim alani: bati duvari boyunca sekiz yer.
	for (int32 i = 0; i < 8; ++i)
	{
		Out = ToWorld(71.6, 11.0 + 1.2 * i, 0.18);
		bool bUsed = false;
		for (const AKDCrate* C : Crates()) { bUsed |= !C->GetShelf() && !C->GetCarrier() && FVector::Dist(C->GetActorLocation(), Out) < 60.f; }
		if (!bUsed) { return true; }
	}
	return false;
}

bool UKDBusinessComponent::BuyMaterial(FName MId, FString& Why)
{
	const FKDMaterialDef* M = FKDBizData::Get().Material(MId);
	FVector At;
	if (!M) { return false; }
	if (!DropSpot(At)) { Why = TEXT("Teslim alanı dolu. Önce kolileri rafa taşı."); return false; }
	if (!Money()->Company(EKDMoney::Malzeme, -M->Price, M->Name)) { Why = FString::Printf(TEXT("Şirket hesabında %d lira yok."), M->Price); return false; }
	SpawnCrate(MId, M->Units, 0, false, At);
	Why = FString::Printf(TEXT("%s kolisi teslim alanına bırakıldı. Rafa taşı."), *M->Name);
	return true;
}

// --- Ekipman

int32 UKDBusinessComponent::CountOf(FName Equip) const
{
	int32 N = 0;
	for (TActorIterator<AKDStation> It(GetWorld()); It; ++It) { N += IsValid(*It) && It->Equip == Equip; }
	if (Equip == TEXT("raf")) { for (TActorIterator<AKDShelf> It(GetWorld()); It; ++It) { N += IsValid(*It) && It->Serial > 0; } }
	for (const AKDCrate* C : Crates()) { N += C->Item == Equip; }
	return N;
}

bool UKDBusinessComponent::HasEquipment(FName Equip) const
{
	for (TActorIterator<AKDStation> It(GetWorld()); It; ++It) { if (IsValid(*It) && It->Equip == Equip) { return true; } }
	return false;
}

bool UKDBusinessComponent::BuyEquipment(FName EId, FString& Why)
{
	const FKDEquipDef* E = FKDBizData::Get().Equip(EId);
	FVector At;
	if (!E) { return false; }
	if (Debt > 0) { Why = TEXT("Önce şirketin borcu kapanmalı."); return false; }
	if (CountOf(EId) >= E->MaxAt(Level)) { Why = TEXT("Bu seviyede daha fazlası sığmaz."); return false; }
	if (!DropSpot(At)) { Why = TEXT("Teslim alanı dolu."); return false; }
	if (!Money()->Company(EKDMoney::Ekipman, -E->Price, E->Name)) { Why = FString::Printf(TEXT("Şirket hesabında %d lira yok."), E->Price); return false; }
	SpawnCrate(EId, 1, 0, false, At);
	Why = E->Name + TEXT(" kolide geldi. Taşı ve boş bir yere bakıp E ile kur.");
	return true;
}

AActor* UKDBusinessComponent::SpawnEquipment(FName EId, const FVector& Where, float Yaw, int32 InSerial)
{
	const FKDEquipDef* E = FKDBizData::Get().Equip(EId);
	if (!E) { return nullptr; }
	const int32 S = InSerial ? InSerial : NextSerial++;
	const FTransform T(FRotator(0, Yaw, 0), Where);
	if (E->Slots > 0)
	{
		AKDShelf* H = GetWorld()->SpawnActorDeferred<AKDShelf>(AKDShelf::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		H->Letter = 4; H->Serial = S;
		H->FinishSpawning(T);
		return H;
	}
	AKDStation* X = GetWorld()->SpawnActorDeferred<AKDStation>(AKDStation::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	X->Equip = EId; X->Serial = S;
	X->FinishSpawning(T);
	return X;
}

bool UKDBusinessComponent::FindPlace(const AKDCharacter& Who, FName Equip, FVector& Where, float& Yaw, FString& Why) const
{
	const FKDEquipDef* E = FKDBizData::Get().Equip(Equip);
	if (!E) { return false; }
	const FKDLevelDef& L = FKDBizData::Get().Level(Level);
	// Ekipman onunu oyuncuya doner, 90 dereceye ve 10 santime oturur.
	const float Snap = FMath::RoundToFloat(Who.GetActorRotation().Yaw / 90.f) * 90.f;
	const FVector Dir = FRotator(0, Snap, 0).Vector();
	FVector P = Who.GetActorLocation() + Dir * (E->HalfX + 95.f);
	P = FVector(FMath::GridSnap(P.X, 10.0), FMath::GridSnap(P.Y, 10.0), 2.0);
	Yaw = FRotator::NormalizeAxis(Snap + 180.f);
	Where = P;
	const bool bTurned = FMath::Abs(Dir.Y) > 0.5f;
	const float HX = bTurned ? E->HalfY : E->HalfX, HY = bTurned ? E->HalfX : E->HalfY;
	const double X0 = L.X0 * 100, X1 = L.X1 * 100, Y0 = -L.Y1 * 100, Y1 = -L.Y0 * 100;
	// Onunde bir kisi durabilsin.
	const FVector Stand = P - Dir * (E->HalfX + 45.f);
	if (P.X - HX < X0 || P.X + HX > X1 || P.Y - HY < Y0 || P.Y + HY > Y1 || Stand.X < X0 || Stand.X > X1 || Stand.Y < Y0 || Stand.Y > Y1) { Why = TEXT("Çalışma alanının dışında"); return false; }
	FCollisionQueryParams Q;
	Q.AddIgnoredActor(&Who);
	if (Who.GetHeld()) { Q.AddIgnoredActor(Who.GetHeld()); }
	const FQuat Rot = FRotator(0, Yaw, 0).Quaternion();
	if (GetWorld()->OverlapBlockingTestByChannel(P + FVector(0, 0, 60), Rot, ECC_Pawn, FCollisionShape::MakeBox(FVector(E->HalfX, E->HalfY, 50.f)), Q)
		|| GetWorld()->OverlapBlockingTestByChannel(Stand + FVector(0, 0, 60), Rot, ECC_Pawn, FCollisionShape::MakeBox(FVector(34.f, 34.f, 50.f)), Q)) { Why = TEXT("Buraya sığmıyor"); return false; }
	return true;
}

bool UKDBusinessComponent::Install(AKDCharacter& Who, FString& Why)
{
	AKDCrate* C = Who.GetHeld();
	FVector At;
	float Yaw = 0.f;
	if (!C || !State()->bLeased || !FindPlace(Who, C->Item, At, Yaw, Why)) { return false; }
	const FName EId = C->Item;
	Who.DropHeld();
	C->Destroy();
	SpawnEquipment(EId, At, Yaw);
	Why = FKDBizData::Get().ItemName(EId) + TEXT(" kuruldu.");
	UE_LOG(LogTemp, Display, TEXT("EKIPMAN %s kuruldu: %s"), *EId.ToString(), *At.ToCompactString());
	Touch();
	return true;
}

bool UKDBusinessComponent::Uninstall(int32 Serial, FString& Why)
{
	if (Serial <= 0) { return false; }
	AActor* Found = nullptr;
	FName EId = TEXT("raf");
	for (TActorIterator<AKDShelf> It(GetWorld()); It; ++It)
	{
		if (!IsValid(*It) || It->Serial != Serial) { continue; }
		for (const AKDCrate* C : Crates()) { if (C->GetShelf() == *It) { Why = TEXT("Önce rafı boşalt."); return false; } }
		Found = *It;
	}
	for (TActorIterator<AKDStation> It(GetWorld()); It; ++It)
	{
		if (!IsValid(*It) || It->Serial != Serial) { continue; }
		if (!It->Product.IsNone() || It->GetOutput()) { Why = TEXT("Üstünde iş var."); return false; }
		Found = *It; EId = It->Equip;
	}
	if (!Found) { return false; }
	const FVector At = Found->GetActorLocation();
	Found->Destroy();
	SpawnCrate(EId, 1, 0, false, FVector(At.X, At.Y, 18.f));
	Why = FKDBizData::Get().ItemName(EId) + TEXT(" kolilendi. Taşıyıp yeniden kurabilirsin.");
	return true;
}

// --- Musteri

int32 UKDBusinessComponent::KeptBy(FName Npc) const { const FKDKept* K = Kept.FindByPredicate([Npc](const FKDKept& X) { return X.Npc == Npc; }); return K ? K->Count : 0; }
void UKDBusinessComponent::AddRep(int32 Amount) { State()->BizRep = FMath::Clamp(State()->BizRep + Amount, 0, 100); }

int32 UKDBusinessComponent::OfferState(const FKDBizOrderDef& D, const AKDPlayerState& PS) const
{
	const AKDGameState* GS = State();
	const FKDClock C = GS->GetClock();
	for (const FKDCustomerOrder& O : Orders)
	{
		if (O.Def != D.Id) { continue; }
		if (O.State == EKDOrder::Acik) { return 2; }
		if (O.DoneDay == C.Day) { return 3; }
	}
	const bool bOk = GS->bLeased && Level >= D.Level && GS->BizRep >= D.Rep && PS.TrustOf(D.Customer) >= D.Trust && KeptBy(D.Customer) >= D.Kept
		&& PS.Get().Suspicion < FKDBizData::Get().SuspicionLimit && (D.DueDays > 0 || C.Minute < D.DueMinute - 20.f);
	return bOk ? 1 : 0;
}

bool UKDBusinessComponent::TakeOrder(AKDPlayerState& PS, FName Def, FString& Why)
{
	const FKDBizOrderDef* D = FKDBizData::Get().Order(Def);
	if (!D) { return false; }
	const int32 S = OfferState(*D, PS);
	if (S != 1) { Why = S == 2 ? TEXT("Bu sipariş zaten açık.") : S == 3 ? TEXT("Bugünlük bu kadar.") : TEXT("Bu sipariş henüz sana açık değil."); return false; }
	Orders.RemoveAll([](const FKDCustomerOrder& O) { return O.State != EKDOrder::Acik; });
	FKDCustomerOrder& O = Orders.AddDefaulted_GetRef();
	O.Serial = NextSerial++; O.Def = Def; O.TakenBy = PS.GetPlayerName(); O.DueDay = State()->GetClock().Day + D->DueDays; O.State = EKDOrder::Acik;
	Why = FString::Printf(TEXT("Sipariş alındı: %d x %s, %d lira."), D->Count, *FKDBizData::Get().ItemName(D->Product), D->Pay);
	UE_LOG(LogTemp, Display, TEXT("MUSTERI %s siparisi alindi: %s"), *Def.ToString(), *O.TakenBy);
	Touch();
	return true;
}

const FKDCustomerOrder* UKDBusinessComponent::OrderFor(const AKDCrate& C, FName Npc) const
{
	if (!C.IsPacked()) { return nullptr; }
	return Orders.FindByPredicate([&](const FKDCustomerOrder& O)
	{
		const FKDBizOrderDef* D = O.State == EKDOrder::Acik ? FKDBizData::Get().Order(O.Def) : nullptr;
		return D && D->Customer == Npc && D->Product == C.Item;
	});
}

bool UKDBusinessComponent::Deliver(AKDCharacter& Who, AKDCrate& Box, FName Npc, FString& Line)
{
	const FKDCustomerOrder* Found = OrderFor(Box, Npc);
	if (!Found) { return false; }
	FKDCustomerOrder& O = Orders[int32(Found - Orders.GetData())];
	const FKDBizOrderDef& D = *FKDBizData::Get().Order(O.Def);
	AKDGameState* GS = State();
	O.QualitySum += Box.Quality;
	++O.Delivered;
	++GS->BizDone;
	Who.DropHeld();
	Box.Destroy();
	if (O.Delivered < D.Count)
	{
		Line = FString::Printf(TEXT("Biri geldi, %d tane daha bekliyorum."), D.Count - O.Delivered);
		Touch();
		return true;
	}
	const int32 Q = O.QualitySum / D.Count;
	const bool bGood = Q >= D.MinQuality;
	const int32 Pay = D.Pay * (O.bLate ? 75 : 100) / 100 * (bGood ? 100 : 75) / 100;
	O.State = EKDOrder::Teslim;
	O.DoneDay = GS->GetClock().Day;
	// Anahtar siparis numarasidir: ayni siparis ikinci kez odenemez.
	Money()->Company(EKDMoney::Satis, Pay, FString::Printf(TEXT("%d x %s"), D.Count, *FKDBizData::Get().ItemName(D.Product)), FString::Printf(TEXT("siparis:%d"), O.Serial));
	// Isletmenin itibari ile siparisi alan kisiye duyulan guven ayri islenir.
	AddRep(O.bLate ? (bGood ? 1 : -3) : (bGood ? 5 : -2));
	if (bGood && !O.bLate)
	{
		FKDKept* K = Kept.FindByPredicate([Npc](const FKDKept& X) { return X.Npc == Npc; });
		if (!K) { K = &Kept.AddDefaulted_GetRef(); K->Npc = Npc; }
		++K->Count;
	}
	if (AKDPlayerState* Giver = Online(*GS, O.TakenBy))
	{
		FKDRel& R = Giver->Edit().Rel(Npc);
		++R.Jobs;
		if (!O.bLate) { ++R.Kept; }
		if (AKDNpcDirector* Dir = AKDNpcDirector::Get(GetWorld())) { Dir->Report(Giver, O.bLate ? TEXT("siparis_gecikti") : TEXT("soz_tutuldu"), Npc); }
	}
	Line = O.bLate ? TEXT("Geldi ama saat geçti. Bir kısmını kestim.") : bGood ? TEXT("Tam vaktinde, sağlam paket. Eline sağlık.") : TEXT("Vaktinde ama özensiz. Tam ücretini veremem.");
	Who.ClientTell(FString::Printf(TEXT("Sipariş tamam, kalite %d. Şirket hesabına %d lira yattı."), Q, Pay));
	UE_LOG(LogTemp, Display, TEXT("MUSTERI %s tamam: kalite %d, gec %d, odeme %d, itibar %d"), *O.Def.ToString(), Q, O.bLate, Pay, GS->BizRep);
	Touch();
	return true;
}

void UKDBusinessComponent::TickOrders()
{
	AKDGameState* GS = State();
	const FKDClock C = GS->GetClock();
	AKDNpcDirector* Dir = AKDNpcDirector::Get(GetWorld());
	for (FKDCustomerOrder& O : Orders)
	{
		const FKDBizOrderDef* D = O.State == EKDOrder::Acik ? FKDBizData::Get().Order(O.Def) : nullptr;
		if (!D) { continue; }
		const float Over = (C.Day - O.DueDay) * 1320.f + C.Minute - D->DueMinute;
		if (Over > 0.f && !O.bLate) { O.bLate = true; Touch(); }
		if (Over <= 8.f * FKDNpcData::Get().Npc(D->Customer)->Traits.Patience) { continue; }
		O.State = EKDOrder::Bozuldu;
		O.DoneDay = C.Day;
		AddRep(-8);
		if (AKDPlayerState* Giver = Online(*GS, O.TakenBy)) { ++Giver->Edit().Rel(D->Customer).Broken; if (Dir) { Dir->Report(Giver, TEXT("soz_bozuldu"), D->Customer); } }
		else if (FKDRecord* R = GetWorld()->GetAuthGameMode<AKDGameMode>()->FindKnown(O.TakenBy))
		{
			// Sozu veren oyunda yok: kaydi guncellenir, dondugunde musteri hatirlar.
			if (const FKDEventDef* E = FKDNpcData::Get().Event(TEXT("soz_bozuldu"))) { FKDRel& Rel = R->Rel(D->Customer); ++Rel.Broken; Rel.Learn(*E, EKDHow::Yasadi, C.Day, UKDRules::Get().DailyTrustCap); }
		}
		for (APlayerState* P : GS->PlayerArray) { if (const AKDPlayerState* PS = Cast<AKDPlayerState>(P)) { PS->Tell(FString::Printf(TEXT("%s siparişi yetişmedi. İşletmenin itibarı düştü."), *FKDBizData::Get().ItemName(D->Product))); } }
		UE_LOG(LogTemp, Display, TEXT("MUSTERI %s bozuldu, itibar %d"), *O.Def.ToString(), GS->BizRep);
		Touch();
	}
}

// --- Calisan

int32 UKDBusinessComponent::FreeJobs() const { return State()->bLeased ? FMath::Max(0, FKDBizData::Get().Level(Level).Workers - Staff.Num()) : 0; }

bool UKDBusinessComponent::Hire(AKDPlayerState& PS, FName Npc)
{
	if (FreeJobs() < 1 || Employee(Npc) || !Can(PS.GetPlayerName(), EKDBizCmd::Gorev)) { return false; }
	FKDEmployee& E = Staff.AddDefaulted_GetRef();
	E.Npc = Npc; E.Owner = PS.GetPlayerName();
	Touch();
	return true;
}

void UKDBusinessComponent::Fire(FName Npc) { Staff.RemoveAll([Npc](const FKDEmployee& E) { return E.Npc == Npc; }); Touch(); }

bool UKDBusinessComponent::WorksNow(FName Npc) const
{
	const FKDBizData& D = FKDBizData::Get();
	const FKDEmployee* E = Employee(Npc);
	const float M = State()->GetClock().Minute;
	return E && E->Owed < D.WorkerPay * 2 && M >= D.WorkFrom && M < D.WorkUntil;
}

FString UKDBusinessComponent::DutyName(int32 Duty)
{
	const TArray<FKDProductDef>& P = FKDBizData::Get().Products;
	return Duty <= 0 ? FString(TEXT("siparişlere göre")) : Duty == 1 ? FString(TEXT("malzeme taşı")) : P.IsValidIndex(Duty - 2) ? TEXT("hazırla: ") + P[Duty - 2].Name : FString(TEXT("?"));
}

FName UKDBusinessComponent::NextProduct(const FKDEmployee& E) const
{
	const FKDBizData& Data = FKDBizData::Get();
	if (E.Duty == 1) { return NAME_None; }
	if (Data.Products.IsValidIndex(E.Duty - 2)) { const FName P = Data.Products[E.Duty - 2].Id; return WhyNot(P).IsEmpty() ? P : NAME_None; }
	for (const FKDProductDef& P : Data.Products)
	{
		int32 Need = -ReadyPackages(P.Id);
		for (const FKDCustomerOrder& O : Orders) { const FKDBizOrderDef* D = O.State == EKDOrder::Acik ? Data.Order(O.Def) : nullptr; if (D && D->Product == P.Id) { Need += D->Count - O.Delivered; } }
		for (TActorIterator<AKDStation> It(GetWorld()); It; ++It) { Need -= It->Product == P.Id; }
		if (Need > 0 && WhyNot(P.Id).IsEmpty()) { return P.Id; }
	}
	return NAME_None;
}

AKDCrate* UKDBusinessComponent::NextLoose(const FVector& Near) const
{
	AKDCrate* Best = nullptr;
	float D = 1.e9f;
	for (AKDCrate* C : Crates())
	{
		// Masanin ustundeki paket hazirlayanindir, ekipman kolisini oyuncu kurar.
		if (C->GetShelf() || C->GetCarrier() || FKDBizData::Get().Equip(C->Item) || C->GetActorLocation().Z > 60.f || !IsInsideShop(C->GetActorLocation())) { continue; }
		const float X = FVector::Dist(C->GetActorLocation(), Near);
		if (X < D) { D = X; Best = C; }
	}
	return Best;
}

AKDShelf* UKDBusinessComponent::FreeShelf(const FVector& Near) const
{
	AKDShelf* Best = nullptr;
	float D = 1.e9f;
	for (TActorIterator<AKDShelf> It(GetWorld()); It; ++It)
	{
		const float X = FVector::Dist(It->GetActorLocation(), Near);
		if (IsValid(*It) && It->Letter == 4 && X < D && It->FreeSlot() != INDEX_NONE) { D = X; Best = *It; }
	}
	return Best;
}

AKDStation* UKDBusinessComponent::FreeStation(const FVector& Near) const
{
	AKDStation* Best = nullptr;
	float D = 1.e9f;
	for (TActorIterator<AKDStation> It(GetWorld()); It; ++It) { const float X = FVector::Dist(It->GetActorLocation(), Near); if (IsValid(*It) && It->IsFree() && X < D) { D = X; Best = *It; } }
	return Best;
}

// --- Gelisim ve gun sonu

FString UKDBusinessComponent::UpgradeNeeds(bool& bReady) const
{
	bReady = false;
	const FKDBizData& Data = FKDBizData::Get();
	if (Level >= Data.Levels.Num()) { return TEXT("İşletme son seviyede."); }
	const FKDLevelDef& N = Data.Level(Level + 1);
	const AKDGameState* GS = State();
	bReady = GS->BizDone >= N.Packages && GS->BizRep >= N.Rep && GS->Till >= N.Cost && Debt == 0;
	auto Row = [](bool bOk, const FString& T) { return FString(bOk ? TEXT("\n  tamam: ") : TEXT("\n  eksik: ")) + T; };
	return FString::Printf(TEXT("Seviye %d, %s:"), Level + 1, *N.Name)
		+ Row(GS->BizDone >= N.Packages, FString::Printf(TEXT("%d paket teslimi (sende %d)"), N.Packages, GS->BizDone))
		+ Row(GS->BizRep >= N.Rep, FString::Printf(TEXT("itibar %d (sende %d)"), N.Rep, GS->BizRep))
		+ Row(GS->Till >= N.Cost, FString::Printf(TEXT("%d lira (kasada %d)"), N.Cost, GS->Till))
		+ Row(Debt == 0, TEXT("şirketin borcu olmaması"));
}

bool UKDBusinessComponent::Upgrade(FString& Why)
{
	bool bReady = false;
	Why = UpgradeNeeds(bReady);
	if (!bReady) { return false; }
	const FKDLevelDef& N = FKDBizData::Get().Level(Level + 1);
	if (!Money()->Company(EKDMoney::Gelistirme, -N.Cost, N.Name, FString::Printf(TEXT("seviye:%d"), Level + 1))) { return false; }
	++Level;
	OnRep_Level();
	Why = FString::Printf(TEXT("İşletme %d. seviyeye çıktı: %s."), Level, *N.Name);
	UE_LOG(LogTemp, Display, TEXT("ISLETME seviye %d"), Level);
	return true;
}

int32 UKDBusinessComponent::UpkeepPerDay() const
{
	int32 N = 0;
	for (const FKDEquipDef& E : FKDBizData::Get().Equipment) { N += E.Upkeep * CountOf(E.Id); }
	return N;
}

void UKDBusinessComponent::Charge(EKDMoney Kind, int32 Amount, const FString& Note, const FString& Key, FString& Report)
{
	if (Amount <= 0 || Money()->WasPaid(Key)) { return; }
	const int32 Now = FMath::Min(Amount, State()->Till);
	Money()->Company(Kind, -Now, Note, Key);
	Debt += Amount - Now;
	Report += FString::Printf(TEXT(" %s %d lira%s."), *Note, Amount, Now < Amount ? *FString::Printf(TEXT(" (%d borç yazıldı)"), Amount - Now) : TEXT(""));
}

FString UKDBusinessComponent::CloseDay(int32 Day)
{
	AKDGameState* GS = State();
	if (!GS->bLeased) { return FString(); }
	const FKDBizData& Data = FKDBizData::Get();
	TGuardValue<int32> Book(Money()->BookDay, Day);
	FString T;
	if (Debt > 0 && GS->Till > 0)
	{
		const int32 Pay = FMath::Min(Debt, GS->Till);
		if (Money()->Company(EKDMoney::Borc, -Pay, TEXT("eski borç"))) { Debt -= Pay; T += FString::Printf(TEXT(" Eski borçtan %d lira ödendi."), Pay); }
	}
	for (FKDEmployee& E : Staff)
	{
		const FKDNpcDef* W = FKDNpcData::Get().Npc(E.Npc);
		E.Fatigue = 0.f;
		// Yalnizca calisilan gunun gunlugu. Once kasa, sonra ise alan oder; ikisi de yetmezse alacak birikir.
		if (!W || E.LastWorkDay != Day) { continue; }
		const FString Key = FString::Printf(TEXT("gunluk:%s:%d"), *E.Npc.ToString(), Day);
		if (Money()->WasPaid(Key)) { continue; }
		AKDPlayerState* Boss = Online(*GS, E.Owner);
		if (Money()->Company(EKDMoney::Isci, -Data.WorkerPay, W->Name, Key)) { T += FString::Printf(TEXT(" %s gündeliğini aldı (%d)."), *W->Name, Data.WorkerPay); }
		else if (Boss && Money()->Personal(*Boss, EKDMoney::Isci, -Data.WorkerPay, W->Name, Key)) { T += FString::Printf(TEXT(" %s gündeliğini %s ödedi (%d)."), *W->Name, *Boss->GetPlayerName(), Data.WorkerPay); }
		else
		{
			E.Owed += Data.WorkerPay;
			T += FString::Printf(TEXT(" %s gündeliğini alamadı."), *W->Name);
			if (AKDNpcDirector* Dir = Boss ? AKDNpcDirector::Get(GetWorld()) : nullptr) { Dir->Report(Boss, TEXT("gunluk_odenmedi"), E.Npc); }
		}
	}
	Charge(EKDMoney::Bakim, UpkeepPerDay(), TEXT("Bakım"), FString::Printf(TEXT("bakim:%d"), Day), T);
	if (Day > LeaseDay && (Day - LeaseDay) % FMath::Max(1, Data.RentEvery) == 0) { Charge(EKDMoney::Kira, Data.Level(Level).Rent, TEXT("Haftalık kira"), FString::Printf(TEXT("kira:%d"), Day), T); }
	const FKDDaySum S = Money()->Sum(Day);
	Touch();
	const FString Name = GS->BusinessName.IsEmpty() ? FString(TEXT("Depo 7")) : GS->BusinessName;
	return FString::Printf(TEXT("%s, %d. gün: gelir %d, gider %d, net %+d, kasa %d.%s"), *Name, Day, S.Income(), -S.Expense(), S.Net(), GS->Till, *T);
}

// --- Gorunus

void UKDBusinessComponent::OnRep_Level()
{
	for (AActor* A : Props) { if (IsValid(A)) { A->Destroy(); } }
	Props.Reset();
	UWorld* W = GetWorld();
	if (!W || !W->IsGameWorld()) { return; }
	// Her makine kendi parcasini kurar, agdan yalnizca seviye gider.
	for (const FKDPropDef& D : FKDBizData::Get().Props)
	{
		if (Level < D.From || Level > D.To) { continue; }
		const FVector At = ToWorld(D.X, D.Y, D.Z);
		if (D.Candela > 0.f)
		{
			APointLight* L = W->SpawnActor<APointLight>(At, FRotator::ZeroRotator);
			L->PointLightComponent->SetMobility(EComponentMobility::Movable);
			L->PointLightComponent->SetIntensityUnits(ELightUnits::Candelas);
			L->PointLightComponent->SetIntensity(D.Candela);
			L->PointLightComponent->SetAttenuationRadius(1400.f);
			L->PointLightComponent->SetLightColor(FLinearColor(FColor::FromHex(TEXT("F2C88A"))));
			Props.Add(L);
			continue;
		}
		AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>(At, FRotator(0, D.Yaw, 0));
		UStaticMeshComponent* C = A->GetStaticMeshComponent();
		C->SetMobility(EComponentMobility::Movable);
		C->SetStaticMesh(D.Model == TEXT("Cube") ? LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")) : KDModel(*D.Model));
		C->SetMaterial(0, KDMaterial(*D.Material));
		C->SetCollisionProfileName(D.Solid ? TEXT("BlockAll") : TEXT("NoCollision"));
		A->SetActorScale3D(FVector(D.SX, D.SY, D.SZ));
		Props.Add(A);
	}
}

// --- Kayit

void UKDBusinessComponent::Store(FKDBizSave& S) const
{
	S.Id = Id; S.Level = Level; S.Founder = Founder; S.Partners = Partners; S.LeaseDay = LeaseDay; S.Debt = Debt;
	S.Orders = Orders; S.Staff = Staff; S.Kept = Kept; S.NextSerial = NextSerial;
	const UKDEconomyComponent* E = Money();
	S.Log = E->Log; S.Days = E->Days; S.Keys = E->Keys; S.NextTx = E->NextId;
	// Dunya henuz kurulmadiysa okunan kayit aynen geri yazilir.
	if (bPending) { S.Equipment = Pending.Equipment; S.Crates = Pending.Crates; S.Trike = Pending.Trike; return; }
	if (const AKDTrike* T = AKDTrike::Get(GetWorld())) { S.Trike.bOwned = true; S.Trike.Location = T->GetActorLocation(); S.Trike.Yaw = T->GetActorRotation().Yaw; S.Trike.CareDay = T->CareDay; S.Trike.FuelDay = T->FuelDay; }
	for (TActorIterator<AKDStation> It(GetWorld()); It; ++It)
	{
		if (!IsValid(*It)) { continue; }
		FKDEquipSave& X = S.Equipment.AddDefaulted_GetRef();
		X.Id = It->Equip; X.Serial = It->Serial; X.Location = It->GetActorLocation(); X.Yaw = It->GetActorRotation().Yaw;
		X.Product = It->Product; X.Progress = It->Progress; X.Quality = It->Quality;
	}
	for (TActorIterator<AKDShelf> It(GetWorld()); It; ++It)
	{
		if (!IsValid(*It) || It->Serial <= 0) { continue; }
		FKDEquipSave& X = S.Equipment.AddDefaulted_GetRef();
		X.Id = TEXT("raf"); X.Serial = It->Serial; X.Location = It->GetActorLocation(); X.Yaw = It->GetActorRotation().Yaw;
	}
	for (const AKDCrate* C : Crates())
	{
		FKDCrateSave& X = S.Crates.AddDefaulted_GetRef();
		X.Item = C->Item; X.Units = C->Units; X.Quality = C->Quality; X.bPacked = C->IsPacked();
		X.Shelf = C->GetShelf() ? SerialOf(C->GetShelf()) : -1; X.Slot = C->GetSlot();
		X.Location = C->GetActorLocation(); X.Yaw = C->GetActorRotation().Yaw;
		// Elde tasinan koli, tasiyanin ayaginin dibine yazilir.
		if (const ACharacter* H = C->GetCarrier()) { X.Location = H->GetActorLocation() + H->GetActorForwardVector() * 60.f - FVector(0, 0, 72); }
	}
}

void UKDBusinessComponent::Load(const FKDBizSave& S)
{
	Id = S.Id; Level = S.Level; Founder = S.Founder; Partners = S.Partners; LeaseDay = S.LeaseDay; Debt = S.Debt;
	// Eski kayitta yalnizca var/yok yetkisi vardi.
	for (FKDPartner& P : Partners) { if (!P.bFull && P.Role == EKDRole::Tam) { P.Role = EKDRole::Calisan; } }
	Orders = S.Orders; Staff = S.Staff; Kept = S.Kept; NextSerial = FMath::Max(1, S.NextSerial);
	UKDEconomyComponent* E = Money();
	E->Log = S.Log; E->Days = S.Days; E->Keys = S.Keys; E->NextId = FMath::Max(1, S.NextTx);
	Pending = S;
	bPending = true;
}

void UKDBusinessComponent::Restore()
{
	if (!bPending) { return; }
	bPending = false;
	TMap<int32, AKDShelf*> Shelves;
	if (Pending.Trike.bOwned)
	{
		AKDTrike* T = AKDTrike::Spawn(*GetWorld(), Pending.Trike.Location, Pending.Trike.Yaw);
		T->CareDay = Pending.Trike.CareDay; T->FuelDay = Pending.Trike.FuelDay;
		if (T->Cargo) { Shelves.Add(AKDCargo::CargoSerial, T->Cargo); }
	}
	for (const FKDEquipSave& X : Pending.Equipment)
	{
		AActor* A = SpawnEquipment(X.Id, X.Location, X.Yaw, X.Serial);
		if (AKDShelf* H = Cast<AKDShelf>(A)) { Shelves.Add(X.Serial, H); }
		if (AKDStation* T = Cast<AKDStation>(A)) { T->Product = X.Product; T->Progress = X.Progress; T->Quality = X.Quality; }
	}
	for (TActorIterator<AKDShelf> It(GetWorld()); It; ++It) { if (It->Letter == 4 && It->Serial == 0) { Shelves.Add(0, *It); } }
	for (const FKDCrateSave& X : Pending.Crates)
	{
		AKDCrate* C = SpawnCrate(X.Item, X.Units, X.Quality, X.bPacked, X.Location, X.Yaw);
		if (AKDShelf** H = Shelves.Find(X.Shelf)) { C->PutOn(**H, X.Slot); }
	}
	Pending = FKDBizSave();
	OnRep_Level();
	Touch();
}
