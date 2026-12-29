#include "KDProps.h"
#include "KDCharacter.h"
#include "KDGameMode.h"
#include "KDGameState.h"
#include "KDModels.h"
#include "KDPlayerState.h"
#include "KDRules.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"

namespace
{
	const TCHAR* Letters[] = { TEXT("A"), TEXT("B"), TEXT("C"), TEXT("D") };
	const TCHAR* LetterOf(int32 L) { return Letters[FMath::Clamp(L, 0, 3)]; }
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
	Sign->SetText(FText::FromString(FString::Printf(TEXT("RAF %s"), LetterOf(Letter))));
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
	for (int32 i = 0; i < Slots; ++i) { if (!(Used & (1 << i))) { return i; } }
	return INDEX_NONE;
}

FString AKDShelf::Prompt(const AKDCharacter& Who, bool& bOk) const
{
	const AKDCrate* C = Who.GetHeld();
	if (!C) { bOk = false; return FString(); }
	bOk = FreeSlot() != INDEX_NONE;
	return bOk ? FString::Printf(TEXT("Raf %s: koliyi koy"), LetterOf(Letter)) : FString::Printf(TEXT("Raf %s dolu"), LetterOf(Letter));
}

void AKDShelf::Use(AKDCharacter& Who)
{
	AKDCrate* C = Who.GetHeld();
	AKDPlayerState* PS = Who.GetPlayerState<AKDPlayerState>();
	if (!C || !PS) { return; }
	if (C->Letter != Letter)
	{
		const uint8 Bit = uint8(1 << Letter);
		const bool bFirst = PS->Get().bOnShift && !(C->ErrorMask & Bit);
		if (bFirst) { C->ErrorMask |= Bit; PS->AddShiftError(); }
		Who.ClientTell(FString::Printf(TEXT("Yanlış raf: etikette %s yazıyor, bu raf %s.%s"), C->LetterText(), LetterOf(Letter), bFirst ? TEXT(" Hata yazıldı.") : TEXT("")));
		return;
	}
	Who.PlaceOnShelf(*this, FreeSlot());
	PS->AddShiftCrate();
}

// --- Koli

AKDCrate::AKDCrate()
{
	PrimaryActorTick.bCanEverTick = true;
	Box = AddMesh(TEXT("Box"));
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
	for (UTextRenderComponent* L : { LabelA.Get(), LabelB.Get(), LabelTop.Get() })
	{
		L->SetText(FText::FromString(LetterText()));
		L->SetTextRenderColor(FColor(4, 3, 2));
	}
}

void AKDCrate::BeginPlay()
{
	Super::BeginPlay();
	Home = GetActorTransform();
	if (HasAuthority()) { Rest = Home.GetLocation(); RestYaw = Home.Rotator().Yaw; }
}

void AKDCrate::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKDCrate, Letter);
	DOREPLIFETIME(AKDCrate, Carrier);
	DOREPLIFETIME(AKDCrate, Shelf);
	DOREPLIFETIME(AKDCrate, Slot);
	DOREPLIFETIME(AKDCrate, Rest);
	DOREPLIFETIME(AKDCrate, RestYaw);
}

const TCHAR* AKDCrate::LetterText() const { return LetterOf(Letter); }

FTransform AKDCrate::Goal() const
{
	if (Carrier) { return Carrier->HoldTransform(); }
	if (Shelf) { return Shelf->SlotAt(Slot); }
	return FTransform(FRotator(0, RestYaw, 0), Rest);
}

void AKDCrate::OnRep_Moved()
{
	From = GetActorTransform();
	Blend = 0.f;
	const AKDPlayerState* PS = Carrier ? StateOf(*Carrier) : nullptr;
	BlendTime = PS ? UKDRules::LiftSeconds(PS->GetEnergy()) : 0.45f;
	// Tasinan koli kimseyi itmez ve gorus testini engellemez.
	SetActorEnableCollision(Carrier == nullptr);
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
	if (Who.GetHeld() || Shelf) { return FString(); }
	if (Carrier) { return FString::Printf(TEXT("Koliyi %s taşıyor"), Carrier->GetPlayerState() ? *Carrier->GetPlayerState()->GetPlayerName() : TEXT("başkası")); }
	bOk = true;
	return FString::Printf(TEXT("Koli, etiket %s: kaldır"), LetterText());
}

void AKDCrate::Use(AKDCharacter& Who)
{
	// Sunucu istekleri sirayla isler: ikinci oyuncu buraya geldiginde Carrier doludur ve Prompt reddeder.
	Carrier = &Who;
	Shelf = nullptr;
	Who.SetHeld(this);
	OnRep_Moved();
	ForceNetUpdate();
}

void AKDCrate::PutOn(AKDShelf& InShelf, int32 InSlot)
{
	Carrier = nullptr; Shelf = &InShelf; Slot = InSlot;
	OnRep_Moved();
	ForceNetUpdate();
}

void AKDCrate::DropAt(const FVector& Where, float Yaw)
{
	Carrier = nullptr; Shelf = nullptr; Rest = Where; RestYaw = Yaw;
	OnRep_Moved();
	ForceNetUpdate();
}

void AKDCrate::ResetHome()
{
	if (Carrier) { return; }
	ErrorMask = 0;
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
	const float To = bOpen ? 1.f : 0.f;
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
	return bBusiness ? TEXT("Tezgâh: işletme defterine bak") : TEXT("Tezgâh: irsaliyeyi kontrol et");
}

void AKDBench::Use(AKDCharacter& Who)
{
	Who.SetWorking(true);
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
	if (GS->bLeased) { Who.ClientOpenNaming(); return; }
	const int32 Part = FMath::Clamp(GS->DepositNeeded() - GS->DepositPaid, 0, UKDRules::Get().DepositStep);
	if (Part > 0 && !PS->ChangeMoney(-Part, TEXT("depozito"))) { return; }
	PS->AddDeposit(Part);
	GS->DepositPaid += Part;
	if (GS->DepositPaid >= GS->DepositNeeded())
	{
		GS->bLeased = true;
		Who.ClientTell(TEXT("Depo 7 artık sizin. Kepenk açılabilir."));
		Who.ClientOpenNaming();
	}
	GS->ForceNetUpdate();
}

// --- Riza

AKDForeman::AKDForeman()
{
	PrimaryActorTick.bCanEverTick = true;
	Blocker = CreateDefaultSubobject<UBoxComponent>(TEXT("Blocker"));
	Blocker->SetupAttachment(Root);
	Blocker->SetBoxExtent(FVector(28, 28, 88));
	Blocker->SetRelativeLocation(FVector(0, 0, 88));
	Blocker->SetCollisionProfileName(TEXT("BlockAll"));
	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetRelativeRotation(FRotator(0, -90, 0));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Look = CreateDefaultSubobject<UKDLookComponent>(TEXT("Look"));
}

void AKDForeman::BeginPlay()
{
	Super::BeginPlay();
	Look->Setup(Mesh);
	// Riza: kir sacli, biyikli, solmus zeytin mont (03 ve 08).
	FKDLook L;
	L.Slot = 4; L.Skin = 2; L.Hair = 2; L.HairColor = 4; L.Beard = 1; L.Top = 0; L.Pants = 1; L.Scarf = 0;
	Look->Apply(L, EKDOutfit::Kendi);
}

void AKDForeman::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKDForeman, TalkingTo);
}

bool AKDForeman::IsHere() const
{
	const float M = ClockOf(this).Minute;
	return M < UKDRules::Get().RizaLeaves;
}

void AKDForeman::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const bool bHere = IsHere();
	SetActorHiddenInGame(!bHere);
	SetActorEnableCollision(bHere);
	if (HasAuthority() && TalkingTo && (!bHere || !IsValid(TalkingTo) || FVector::Dist(TalkingTo->GetActorLocation(), FocusPoint()) > ServerReach + 60.f)) { TalkingTo = nullptr; }

	// Konustugu kisiye, yoksa yakindan gecene bakar. Bostayken irsaliye yazar.
	const AKDCharacter* Near = TalkingTo;
	float Best = 450.f;
	if (!Near)
	{
		for (TActorIterator<AKDCharacter> It(GetWorld()); It; ++It)
		{
			const float D = FVector::Dist(It->GetActorLocation(), GetActorLocation());
			if (D < Best) { Best = D; Near = *It; }
		}
	}
	Look->Anim.bLookAt = Near != nullptr;
	if (Near) { Look->Anim.LookAt = Near->GetPawnViewLocation(); }
	Look->Anim.Talk = TalkingTo ? 1.f : 0.f;
	Look->Anim.Work = Near ? 0.f : 1.f;
}

FString AKDForeman::Prompt(const AKDCharacter& Who, bool& bOk) const
{
	bOk = false;
	if (!IsHere()) { return FString(); }
	if (TalkingTo && TalkingTo != &Who) { return TEXT("Rıza şu an başkasıyla konuşuyor"); }
	if (Who.GetHeld()) { return TEXT("Rıza: \"Önce elindekini bırak.\""); }
	bOk = true;
	return TEXT("Rıza, depo ustabaşı: konuş");
}

FString AKDForeman::Greeting(const AKDPlayerState& PS) const
{
	const FKDRecord& D = PS.Get();
	const FKDClock C = ClockOf(this);
	if (D.bOnShift) { return TEXT("Ne oldu, etiket mi okunmuyor?"); }
	if (UKDRules::Band(PS.GetEnergy()) == 3) { return TEXT("Ayakta uyuyorsun. Dün gece neredeydin?"); }
	if (UKDRules::Band(PS.GetEnergy()) == 2) { return TEXT("Gözlerin kan çanağı. Bugün yavaş git ama yanlış gitme."); }
	if (D.Trust <= 1) { return TEXT("Yine mi sen? Bu sefer işi yarım bırakma."); }
	if (D.Trust >= 4) { return TEXT("Gel bakalım. Sana iş veren pişman olmuyor."); }
	if (D.Perf >= 60) { return TEXT("Günaydın. Defterde adın temiz."); }
	return C.Day == 1 ? TEXT("Yeni misin? Burada koli taşınır, laf taşınmaz.") : TEXT("Buyur, dinliyorum.");
}

void AKDForeman::Use(AKDCharacter& Who)
{
	AKDPlayerState* PS = Who.GetPlayerState<AKDPlayerState>();
	if (!PS) { return; }
	TalkingTo = &Who;
	ForceNetUpdate();
	Who.ClientOpenTalk(this, Greeting(*PS));
}

TArray<TPair<EKDTalk, FString>> AKDForeman::Options(const AKDPlayerState& PS) const
{
	const UKDRules& R = UKDRules::Get();
	const FKDRecord& D = PS.Get();
	const FKDClock C = ClockOf(this);
	TArray<TPair<EKDTalk, FString>> O;
	if (D.bOnShift)
	{
		O.Emplace(EKDTalk::Status, TEXT("Ne kadar işim kaldı?"));
		O.Emplace(EKDTalk::Quit, TEXT("Bugün bırakmam gerek. (Güven kaybedersin)"));
	}
	else
	{
		if (D.ShiftDay != C.Day)
		{
			O.Emplace(EKDTalk::Work, TEXT("İş var mı, şartlar ne?"));
			O.Emplace(EKDTalk::Start, FString::Printf(TEXT("Vardiyaya başlıyorum. (%d koli, %d lira)"), R.ShiftCrates, R.ShiftPay));
		}
		else
		{
			O.Emplace(EKDTalk::Status, TEXT("Bugün nasıldım?"));
			if (!D.bOvertime) { O.Emplace(EKDTalk::Overtime, D.Trust >= R.OvertimeTrust ? FString::Printf(TEXT("Mesaiye kalayım mı? (%d koli, %d lira)"), R.OvertimeCrates, R.OvertimePay) : FString(TEXT("Mesai var mı?"))); }
		}
	}
	O.Emplace(EKDTalk::Bye, TEXT("Kolay gelsin."));
	return O;
}

FString AKDForeman::Answer(AKDCharacter& Who, EKDTalk Choice, bool& bKeep)
{
	bKeep = true;
	AKDPlayerState* PS = Who.GetPlayerState<AKDPlayerState>();
	if (!PS || TalkingTo != &Who || !Options(*PS).ContainsByPredicate([Choice](const TPair<EKDTalk, FString>& O) { return O.Key == Choice; })) { bKeep = false; return FString(); }
	const UKDRules& R = UKDRules::Get();
	const FKDRecord& D = PS->Get();
	const FKDClock C = ClockOf(this);

	auto Begin = [&](bool bOver)
	{
		PS->StartShift(C.Day, C.Minute, bOver);
		int32 Free = 0;
		for (TActorIterator<AKDCrate> It(GetWorld()); It; ++It) { Free += !It->GetShelf() && !It->GetCarrier(); }
		if (Free < R.ShiftCrates * 2) { for (TActorIterator<AKDCrate> It(GetWorld()); It; ++It) { if (It->GetShelf()) { It->ResetHome(); } } }
	};
	switch (Choice)
	{
	case EKDTalk::Work:
		return FString::Printf(TEXT("Koliyi al, etiketine bak, aynı harfli rafa koy. %d koli, %d lira. 08.15'ten sonra gelen geç kalmıştır."), R.ShiftCrates, R.ShiftPay);
	case EKDTalk::Start:
		if (C.Minute >= R.ShiftCloses) { return TEXT("Paydos oldu. Yarın 08.00'de gel."); }
		Begin(false);
		bKeep = false;
		return D.bLate ? TEXT("Saat kaç, haberin var mı? Geç yazdım. Hadi.") : TEXT("Yeleğini giy. Koliler kapının yanında.");
	case EKDTalk::Status:
		if (D.bOnShift) { return FString::Printf(TEXT("%d koliden %d tanesi rafta. Hata: %d."), D.ShiftTarget, D.ShiftDone, D.ShiftErrors); }
		if (D.ShiftDone < D.ShiftTarget) { return TEXT("Yarım bıraktın. Bunu unutmam."); }
		if (D.ShiftErrors > 0) { return FString::Printf(TEXT("İş bitti ama %d yanlış raf var. Etiketi okumadan yürüme."), D.ShiftErrors); }
		return D.bLate ? TEXT("İşin temizdi. Bir de saatinde gelsen.") : TEXT("Temiz iş. Böyle devam et.");
	case EKDTalk::Overtime:
		if (D.Trust < R.OvertimeTrust) { return FString::Printf(TEXT("Mesaiyi güvendiğime veririm. Önce birkaç gün düzgün çalış. (Güven %d, gereken %d)"), D.Trust, R.OvertimeTrust); }
		Begin(true);
		bKeep = false;
		return TEXT("İyi. İki koli daha, sonra evine.");
	case EKDTalk::Quit:
		PS->EndShift(true);
		return TEXT("Peki. Ama koli kendi kendine rafa çıkmıyor.");
	default:
		bKeep = false;
		return TEXT("Hadi.");
	}
}
