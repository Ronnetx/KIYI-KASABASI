#include "KDProps.h"
#include "KDSound.h"
#include "Work/KDTrike.h"
#include "KDCharacter.h"
#include "KDGameMode.h"
#include "NPC/KDNpc.h"
#include "NPC/KDNpcData.h"
#include "KDGameState.h"
#include "KDModels.h"
#include "KDPlayerState.h"
#include "KDRules.h"
#include "Business/KDBusiness.h"
#include "Business/KDStation.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "Online/KDTeam.h"

namespace
{
	const TCHAR* Letters[] = { TEXT("A"), TEXT("B"), TEXT("C"), TEXT("D"), TEXT("7"), TEXT("P") };
	const TCHAR* LetterOf(int32 L) { return Letters[FMath::Clamp(L, 0, 5)]; }
	const AKDPlayerState* StateOf(const AKDCharacter& C) { return C.GetPlayerState<AKDPlayerState>(); }
	FKDClock ClockOf(const AActor* A)
	{
		const AKDGameState* GS = A->GetWorld() ? A->GetWorld()->GetGameState<AKDGameState>() : nullptr;
		return GS ? GS->GetClock() : FKDClock();
	}
	UTextRenderComponent* AddText(AActor* Owner, USceneComponent* Root, const TCHAR* Name, float Size, const FVector& At, float Yaw)
	{
		UTextRenderComponent* T = Owner->CreateDefaultSubobject<UTextRenderComponent>(Name);
		T->SetupAttachment(Root);
		T->SetWorldSize(Size);
		T->SetHorizontalAlignment(EHTA_Center);
		T->SetVerticalAlignment(EVRTA_TextCenter);
		T->SetRelativeLocationAndRotation(At, FRotator(0, Yaw, 0));
		T->SetTextRenderColor(FColor::FromHex(TEXT("F2E6CF")));
		return T;
	}
}

AKDInteractable::AKDInteractable()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(10.f);
	// Duran nesne agda uyur: durumu degisen her yer ForceNetUpdate cagirir, o da bir kez uyandirir.
	NetDormancy = DORM_DormantAll;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
}

UStaticMeshComponent* AKDInteractable::AddMesh(const TCHAR* Name, bool bSolid)
{
	UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	C->SetupAttachment(Root);
	C->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
	return C;
}

void AKDInteractable::Dress(UStaticMeshComponent* C, const TCHAR* Model, const TCHAR* Material) const
{
	if (UStaticMesh* M = KDModel(Model)) { C->SetStaticMesh(M); }
	if (UMaterialInterface* M = KDMaterial(Material)) { C->SetMaterial(0, M); }
}

// --- Raf: +X yuzunden kullanilir

AKDShelf::AKDShelf()
{
	Frame = AddMesh(TEXT("Frame"));
	Sign = AddText(this, Root, TEXT("Sign"), 34.f, FVector(34, 0, 205), 0.f);
}

void AKDShelf::OnConstruction(const FTransform& T)
{
	Super::OnConstruction(T);
	Dress(Frame, TEXT("SM_Raf"), TEXT("M_Pas"));
	Relabel();
}

// Sonradan kurulan rafin harfi istemciye ilk paketle gelir, yazi o zaman yenilenir.
void AKDShelf::BeginPlay() { Super::BeginPlay(); Relabel(); }

void AKDShelf::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKDShelf, Letter);
	DOREPLIFETIME(AKDShelf, Serial);
}

void AKDShelf::Relabel()
{
	Sign->SetText(FText::FromString(FString::Printf(TEXT("%s %s"), Letter == 4 ? TEXT("PAKET") : TEXT("RAF"), LetterOf(Letter))));
}

FTransform AKDShelf::SlotAt(int32 Index) const
{
	const FVector Local(0.f, (Index % 3 - 1) * 72.f, (Index < 3 ? 85.f : 145.f) + AKDCrate::HalfZ);
	return FTransform(GetActorRotation(), GetActorTransform().TransformPosition(Local));
}

int32 AKDShelf::FreeSlot() const
{
	int32 Used = 0;
	for (TActorIterator<AKDCrate> It(GetWorld()); It; ++It) { if (It->GetShelf() == this) { Used |= 1 << It->GetSlot(); } }
	for (int32 i = 0; i < Capacity(); ++i) { if (!(Used & (1 << i))) { return i; } }
	return INDEX_NONE;
}

FString AKDShelf::Prompt(const AKDCharacter& Who, bool& bOk) const
{
	const AKDCrate* C = Who.GetHeld();
	if (!C) { bOk = false; return FString(); }
	if (C->Letter == 7) { bOk = false; return TEXT("Bu rafa konmaz"); }
	if (C->Letter == 5) { bOk = false; return TEXT("Bu paket rafa değil, sahibine gidecek"); }
	if (C->IsEquipment()) { bOk = false; return FString(); }
	bOk = FreeSlot() != INDEX_NONE;
	return bOk ? FString::Printf(TEXT("Raf %s: koliyi koy"), LetterOf(Letter)) : FString::Printf(TEXT("Raf %s dolu"), LetterOf(Letter));
}

void AKDShelf::Use(AKDCharacter& Who)
{
	AKDCrate* C = Who.GetHeld();
	AKDPlayerState* PS = Who.GetPlayerState<AKDPlayerState>();
	if (!C || !PS || C->IsEquipment() || C->Letter == 7) { return; }
	if (C->Letter != Letter && (C->Letter > 3 || Letter > 3)) { Who.ClientTell(TEXT("Bu koli bu depoya ait değil.")); return; }
	if (C->Letter != Letter)
	{
		const uint8 Bit = uint8(1 << Letter);
		const bool bFirst = PS->Get().bOnShift && PS->Get().JobId() == TEXT("depo") && !(C->ErrorMask & Bit);
		if (bFirst) { C->ErrorMask |= Bit; PS->AddShiftError(); }
		Who.ClientTell(FString::Printf(TEXT("Yanlış raf: etikette %s yazıyor, bu raf %s.%s"), C->LetterText(), LetterOf(Letter), bFirst ? TEXT(" Hata yazıldı.") : TEXT("")));
		return;
	}
	// Fisi yazilmis koli yeniden rafa konunca vardiyaya ikinci kez sayilmaz.
	const bool bCounts = Letter < 4 && !C->IsSealed();
	Who.PlaceOnShelf(*this, FreeSlot());
	if (bCounts) { PS->AddShiftCrate(); GetWorld()->GetGameState<AKDGameState>()->Team->AddCrew(PS); }
	else if (Letter < 4) { return; } else { GetWorld()->GetGameState<AKDGameState>()->Biz->Touch(); }
}

// --- Koli

AKDCrate::AKDCrate()
{
	PrimaryActorTick.bCanEverTick = true;
	Box = AddMesh(TEXT("Box"));
	Box->SetCanEverAffectNavigation(false);
	LabelA = AddText(this, Root, TEXT("LabelA"), 17.f, FVector(-HalfX - 1.4f, 0, 0), 180.f);
	LabelB = AddText(this, Root, TEXT("LabelB"), 17.f, FVector(HalfX + 1.4f, 0, 0), 0.f);
	// Ustteki harfi tasiyan kisi okur.
	LabelTop = AddText(this, Root, TEXT("LabelTop"), 20.f, FVector(0, 0, 16.6f), 0.f);
	LabelTop->SetRelativeRotation(FRotationMatrix::MakeFromXZ(FVector::UpVector, FVector::ForwardVector).Rotator());
}

void AKDCrate::OnConstruction(const FTransform& T)
{
	Super::OnConstruction(T);
	Dress(Box, TEXT("SM_Koli"), TEXT("M_Koli"));
	Relabel();
}

bool AKDCrate::IsEquipment() const { return Letter == 4 && FKDBizData::Get().Equip(Item) != nullptr; }

FString AKDCrate::ItemText() const
{
	const FString N = FKDBizData::Get().ItemName(Item);
	return bPacked ? FString::Printf(TEXT("%s (kalite %d)"), *N, Quality) : IsEquipment() ? N + TEXT(" kolisi") : FString::Printf(TEXT("%s kolisi (%d paketlik)"), *N, Units);
}

void AKDCrate::Relabel()
{
	const FKDMaterialDef* M = FKDBizData::Get().Material(Item);
	const FString Short = bSealed ? FString::Printf(TEXT("SEVK %s"), LetterText()) : Letter != 4 || Item.IsNone() ? FString(LetterText()) : bPacked ? FString(TEXT("PAKET")) : M ? M->Label : FString(TEXT("KUR"));
	for (UTextRenderComponent* L : { LabelA.Get(), LabelB.Get(), LabelTop.Get() })
	{
		L->SetText(FText::FromString(Short));
		if (Letter < 4) { L->SetWorldSize(bSealed ? 10.f : L == LabelTop ? 20.f : 17.f); }
		if (Letter == 4) { L->SetWorldSize(10.f); }
		L->SetTextRenderColor(FColor(4, 3, 2));
	}
}

void AKDCrate::BeginPlay()
{
	Super::BeginPlay();
	Home = GetActorTransform();
	Relabel();
	if (HasAuthority()) { Rest = Home.GetLocation(); RestYaw = Home.Rotator().Yaw; }
}

void AKDCrate::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKDCrate, Letter);
	DOREPLIFETIME(AKDCrate, Order);
	DOREPLIFETIME(AKDCrate, Item);
	DOREPLIFETIME(AKDCrate, Units);
	DOREPLIFETIME(AKDCrate, Quality);
	DOREPLIFETIME(AKDCrate, bPacked);
	DOREPLIFETIME(AKDCrate, bSealed);
	DOREPLIFETIME(AKDCrate, Carrier);
	DOREPLIFETIME(AKDCrate, Shelf);
	DOREPLIFETIME(AKDCrate, Slot);
	DOREPLIFETIME(AKDCrate, Rest);
	DOREPLIFETIME(AKDCrate, RestYaw);
}

const TCHAR* AKDCrate::LetterText() const { return LetterOf(Letter); }

FTransform AKDCrate::Goal() const
{
	if (const AKDCharacter* C = Cast<AKDCharacter>(Carrier)) { return C->HoldTransform(); }
	if (const AKDNpc* N = Cast<AKDNpc>(Carrier)) { return N->HoldTransform(); }
	if (Shelf) { return Shelf->SlotAt(Slot); }
	return FTransform(FRotator(0, RestYaw, 0), Rest);
}

void AKDCrate::OnRep_Sealed() { Relabel(); }
void AKDCrate::SetSealed(bool b) { bSealed = b; Relabel(); ForceNetUpdate(); }

void AKDCrate::OnRep_Moved()
{
	From = GetActorTransform();
	Blend = 0.f;
	const AKDPlayerState* PS = Carrier ? Carrier->GetPlayerState<AKDPlayerState>() : nullptr;
	BlendTime = PS ? PS->Get().LiftSeconds(PS->GetEnergy()) : 0.45f;
	// Tasinan koli kimseyi itmez ve gorus testini engellemez.
	SetActorEnableCollision(Carrier == nullptr);
	if (HasActorBegunPlay()) { KDSoundAt(this, Letter == 7 ? TEXT("S_Tabak") : Carrier ? TEXT("S_KoliAl") : TEXT("S_KoliKoy"), GetActorLocation()); }
}

void AKDCrate::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Blend = FMath::Min(1.f, Blend + DeltaSeconds / BlendTime);
	if (Blend >= 1.f && !Carrier && GetActorTransform().Equals(Goal(), 0.1f)) { return; }
	const float A = FMath::InterpEaseInOut(0.f, 1.f, Blend, 2.f);
	const FTransform G = Goal();
	FTransform T;
	T.Blend(From, G, A);
	SetActorTransform(T);
}

void AKDCrate::Grips(FVector& L, FVector& R) const
{
	// Eller kutunun iki yaninda, orta yukseklikte. Tasiyanin solu, kutunun -Y tarafi.
	const FTransform T = GetActorTransform();
	L = T.TransformPosition(FVector(-3.f, -HalfY - 3.f, -2.f));
	R = T.TransformPosition(FVector(-3.f, HalfY + 3.f, -2.f));
}

FString AKDCrate::Prompt(const AKDCharacter& Who, bool& bOk) const
{
	bOk = false;
	if (Who.GetHeld()) { return FString(); }
	if (bSealed && Shelf)
	{
		if (Shelf->IsA<AKDDock>()) { return FString(); }
		bOk = true;
		return FString::Printf(TEXT("Sevk kolisi %s: raftan al, yükleme alanına götür"), LetterText());
	}
	const bool bCargo = Shelf && Shelf->IsA<AKDCargo>();
	if (Shelf && Letter != 4 && !bCargo) { return FString(); }
	if (Carrier) { return FString::Printf(TEXT("Koliyi %s taşıyor"), Carrier->GetPlayerState() ? *Carrier->GetPlayerState()->GetPlayerName() : TEXT("başkası")); }
	bOk = true;
	if (const FKDOrderDef* O = FKDNpcData::Get().Order(Order)) { return FString::Printf(TEXT("%s: kaldır (teslim: %s)"), *O->Name, *FKDNpcData::Get().Npc(O->To)->Name); }
	if (Letter == 4) { return ItemText() + (bPacked ? TEXT(": teslimat için al") : IsEquipment() ? TEXT(": al, boş yere bakıp E ile kur") : bCargo ? TEXT(": kasadan al") : Shelf ? TEXT(": raftan al") : TEXT(": kaldır, rafa taşı")); }
	return FString::Printf(TEXT("Koli, etiket %s: kaldır"), LetterText());
}

void AKDCrate::Use(AKDCharacter& Who)
{
	// Sunucu istekleri sirayla isler: ikinci oyuncu buraya geldiginde Carrier doludur ve Prompt reddeder.
	TakeBy(Who);
	Who.SetHeld(this);
}

void AKDCrate::TakeBy(ACharacter& Who)
{
	Carrier = &Who;
	Shelf = nullptr;
	OnRep_Moved();
	// Tasiyan uzaktan gorus alanina girebilir: tasinirken uyumaz.
	SetNetDormancy(DORM_Awake);
	ForceNetUpdate();
}

void AKDCrate::PutOn(AKDShelf& InShelf, int32 InSlot)
{
	Carrier = nullptr; Shelf = &InShelf; Slot = InSlot;
	OnRep_Moved();
	ForceNetUpdate();
	SetNetDormancy(DORM_DormantAll);
}

void AKDCrate::DropAt(const FVector& Where, float Yaw)
{
	Carrier = nullptr; Shelf = nullptr; Rest = Where; RestYaw = Yaw;
	OnRep_Moved();
	ForceNetUpdate();
	SetNetDormancy(DORM_DormantAll);
}

void AKDCrate::ResetHome()
{
	// Isletmenin malzemesi ve paketleri gece yerinde kalir, yalnizca depo kolileri basa doner.
	if (Carrier || Letter == 4) { return; }
	ErrorMask = 0;
	if (bSealed) { SetSealed(false); }
	DropAt(Home.GetLocation(), Home.Rotator().Yaw);
}

// --- Yatak: +X ayak ucu

AKDBed::AKDBed()
{
	Frame = AddMesh(TEXT("Frame"));
	Blanket = AddMesh(TEXT("Blanket"), false);
}

void AKDBed::OnConstruction(const FTransform& T)
{
	Super::OnConstruction(T);
	Dress(Frame, TEXT("SM_Yatak"), TEXT("M_Ahsap"));
	Dress(Blanket, TEXT("SM_YatakOrtusu"), TEXT("M_Siva"));
}

FString AKDBed::Prompt(const AKDCharacter& Who, bool& bOk) const
{
	bOk = false;
	const AKDPlayerState* PS = StateOf(Who);
	if (!PS || Who.GetHeld()) { return FString(); }
	if (PS->GetSlot() != Room) { return TEXT("Bu yatak arkadaşının"); }
	if (ClockOf(this).Minute < UKDRules::Get().BedOpens) { return TEXT("Yatak: 22.00'den sonra yatabilirsin"); }
	bOk = true;
	const float M = ClockOf(this).Minute;
	return M <= 1500.f ? TEXT("Yatağa yat (yarın dinç uyanırsın)") : M < 1620.f ? TEXT("Yatağa yat (yarın yorgun uyanırsın)") : TEXT("Yatağa yat (yarın bitkin uyanırsın)");
}

void AKDBed::Use(AKDCharacter& Who) { Who.SetSleeping(this); }

// --- Kapi: mentese aktorun yerinde, kanat +Y'ye uzanir

AKDDoor::AKDDoor()
{
	PrimaryActorTick.bCanEverTick = true;
	Leaf = AddMesh(TEXT("Leaf"));
	// Yol agi kapilari acik sayar, NPC onune gelince acar.
	Leaf->SetCanEverAffectNavigation(false);
}

void AKDDoor::OnConstruction(const FTransform& T)
{
	Super::OnConstruction(T);
	Dress(Leaf, TEXT("SM_KapiKanadi"), bShutter ? TEXT("M_Pas") : TEXT("M_Kapi"));
	Leaf->SetRelativeScale3D(FVector(1.f, Width, Height));
}

void AKDDoor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKDDoor, bOpen);
	DOREPLIFETIME(AKDDoor, Side);
}

FVector AKDDoor::FocusPoint() const { return GetActorTransform().TransformPosition(FVector(0, Width * 50.f, FMath::Min(Height * 50.f, 130.f))); }

void AKDDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (CloseIn > 0.f && (CloseIn -= DeltaSeconds) <= 0.f) { bOpen = false; ForceNetUpdate(); }
	const float To = bOpen ? 1.f : 0.f;
	if (bHeard != bOpen) { bHeard = bOpen; KDSoundAt(this, bShutter ? TEXT("S_Kepenk") : TEXT("S_Kapi"), FocusPoint()); }
	if (Swing == To) { return; }
	Swing = FMath::FInterpConstantTo(Swing, To, DeltaSeconds, bShutter ? 0.8f : 2.2f);
	const float A = FMath::InterpEaseInOut(0.f, 1.f, Swing, 2.f);
	if (bShutter) { Leaf->SetRelativeScale3D(FVector(1.f, Width, FMath::Lerp(Height, 0.25f, A))); Leaf->SetRelativeLocation(FVector(0, 0, (Height - FMath::Lerp(Height, 0.25f, A)) * 100.f)); }
	else { Leaf->SetRelativeRotation(FRotator(0, 95.f * A * Side, 0)); }
	// Acilirken kimseyi itmesin.
	Leaf->SetCollisionResponseToChannel(ECC_Pawn, Swing > 0.f && Swing < 1.f ? ECR_Ignore : ECR_Block);
}

FString AKDDoor::Prompt(const AKDCharacter& Who, bool& bOk) const
{
	const AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	if (bShutter && GS && !GS->bLeased) { bOk = false; return TEXT("Kepenk kilitli: Depo 7 kiralık"); }
	bOk = true;
	return bShutter ? (bOpen ? TEXT("Kepengi indir") : TEXT("Kepengi kaldır")) : (bOpen ? TEXT("Kapıyı kapat") : TEXT("Kapıyı aç"));
}

void AKDDoor::Use(AKDCharacter& Who)
{
	// Kanat her zaman oyuncudan uzaga acilir.
	if (!bOpen) { Side = GetActorTransform().InverseTransformPosition(Who.GetActorLocation()).X > 0.f ? 1.f : -1.f; }
	bOpen = !bOpen;
	CloseIn = -1.f;
	ForceNetUpdate();
}

void AKDDoor::PassNpc(const AActor& Who)
{
	const AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	if (bShutter && GS && !GS->bLeased) { return; }
	// Oyuncunun actigi kapiyi NPC kapatmaz.
	if (bOpen) { if (CloseIn > 0.f) { CloseIn = 2.5f; } return; }
	Side = GetActorTransform().InverseTransformPosition(Who.GetActorLocation()).X > 0.f ? 1.f : -1.f;
	bOpen = true;
	CloseIn = 2.5f;
	ForceNetUpdate();
}

// --- Aski

AKDWardrobe::AKDWardrobe() { Frame = AddMesh(TEXT("Frame")); }
void AKDWardrobe::OnConstruction(const FTransform& T) { Super::OnConstruction(T); Dress(Frame, TEXT("SM_Aski"), TEXT("M_Ahsap")); }
void AKDWardrobe::Use(AKDCharacter& Who) { Who.ClientOpenWardrobe(); }

// --- Tezgah

AKDBench::AKDBench() { Table = AddMesh(TEXT("Table")); }
void AKDBench::OnConstruction(const FTransform& T) { Super::OnConstruction(T); Dress(Table, TEXT("SM_Masa"), TEXT("M_Ahsap")); }

FString AKDBench::Prompt(const AKDCharacter& Who, bool& bOk) const
{
	bOk = !Who.GetHeld();
	if (!bOk) { return FString(); }
	if (bBusiness) { return TEXT("Tezgâh: işletmeyi yönet"); }
	if (IsValid(User) && User != &Who) { bOk = false; return FString::Printf(TEXT("Tezgâhı %s kullanıyor"), User->GetPlayerState() ? *User->GetPlayerState()->GetPlayerName() : TEXT("başkası")); }
	return TEXT("Tezgâh: irsaliye ve ortak sevkiyat");
}

void AKDBench::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const { Super::GetLifetimeReplicatedProps(OutLifetimeProps); DOREPLIFETIME(AKDBench, User); }
void AKDBench::Leave(const AKDCharacter* Who) { if (User == Who) { User = nullptr; ForceNetUpdate(); } }

void AKDBench::Use(AKDCharacter& Who)
{
	Who.SetWorking(true);
	if (!bBusiness) { User = &Who; ForceNetUpdate(); }
	Who.ClientOpenBook(bBusiness);
}

// --- Kira levhasi

AKDLease::AKDLease()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.5f;
	Board = AddMesh(TEXT("Board"));
	Board->SetRelativeLocation(FVector(0, 0, 150));
	Board->SetRelativeScale3D(FVector(0.06f, 1.5f, 0.9f));
	Text = AddText(this, Root, TEXT("Text"), 15.f, FVector(5, 0, 150), 0.f);
}

void AKDLease::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Board->GetStaticMesh())
	{
		Board->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		Board->SetMaterial(0, KDMaterial(TEXT("M_Kapi")));
	}
	const AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	if (!GS) { return; }
	const FString T = GS->bLeased ? (GS->BusinessName.IsEmpty() ? FString(TEXT("DEPO 7<br>kiralandı")) : GS->BusinessName)
		: FString::Printf(TEXT("DEPO 7 KİRALIK<br>Depozito %d / %d"), GS->DepositPaid, GS->DepositNeeded());
	Text->SetText(FText::FromString(T.Replace(TEXT("<br>"), TEXT("\n"))));
}

FString AKDLease::Prompt(const AKDCharacter& Who, bool& bOk) const
{
	const AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	const AKDPlayerState* PS = StateOf(Who);
	bOk = false;
	if (!GS || !PS || Who.GetHeld()) { return FString(); }
	if (GS->bLeased)
	{
		bOk = true;
		return GS->BusinessName.IsEmpty() ? TEXT("Depo 7 sizin: işletmeye isim ver") : FString::Printf(TEXT("%s: ismi değiştir"), *GS->BusinessName);
	}
	const int32 Part = FMath::Clamp(GS->DepositNeeded() - GS->DepositPaid, 0, UKDRules::Get().DepositStep);
	bOk = PS->Get().Money >= Part;
	return bOk ? FString::Printf(TEXT("Depozitoya %d lira yatır (%d / %d)"), Part, GS->DepositPaid, GS->DepositNeeded())
		: FString::Printf(TEXT("Depozito için %d lira gerekli (%d / %d)"), Part, GS->DepositPaid, GS->DepositNeeded());
}

void AKDLease::Use(AKDCharacter& Who)
{
	AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	AKDPlayerState* PS = Who.GetPlayerState<AKDPlayerState>();
	if (!GS || !PS) { return; }
	if (GS->bLeased) { if (GS->Biz->IsFull(PS->GetPlayerName())) { Who.ClientOpenNaming(); } else { Who.ClientTell(TEXT("İşletmenin adını tam yetkili ortaklar değiştirir.")); } return; }
	const int32 Part = FMath::Clamp(GS->DepositNeeded() - GS->DepositPaid, 0, UKDRules::Get().DepositStep);
	if (Part > 0 && !PS->ChangeMoney(-Part, TEXT("depozito"), EKDMoney::Kira)) { return; }
	PS->AddDeposit(Part);
	GS->DepositPaid += Part;
	if (GS->DepositPaid >= GS->DepositNeeded())
	{
		GS->Biz->Open();
		Who.ClientTell(TEXT("Depo 7 artık sizin. Kepenk açılabilir."));
		Who.ClientOpenNaming();
	}
	GS->ForceNetUpdate();
}

