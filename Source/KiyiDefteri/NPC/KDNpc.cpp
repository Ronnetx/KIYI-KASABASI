#include "NPC/KDNpc.h"
#include "KDSound.h"
#include "Business/KDBusiness.h"
#include "Business/KDStation.h"
#include "NPC/KDNpcDirector.h"
#include "NPC/KDTalk.h"
#include "KDCharacter.h"
#include "KDGameState.h"
#include "KDModels.h"
#include "KDPlayerState.h"
#include "KDRules.h"
#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "Net/UnrealNetwork.h"

namespace
{
	const AKDGameState* GameOf(const AActor* A) { return A->GetWorld() ? A->GetWorld()->GetGameState<AKDGameState>() : nullptr; }
	/** Uzakta beden yurutulmez: yol bir kez bulunur, konum saniyede bir ilerletilir. */
	constexpr float FarOn = 5000.f, FarOff = 4200.f;
}

AKDNpc::AKDNpc()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicatingMovement(true);
	SetNetUpdateFrequency(12.f);
	SetMinNetUpdateFrequency(3.f);
	SetNetCullDistanceSquared(FMath::Square(9000.f));
	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::Disabled;
	GetCapsuleComponent()->InitCapsuleSize(32.f, 88.f);
	GetCapsuleComponent()->SetCanEverAffectNavigation(false);
	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* M = GetCharacterMovement();
	M->bOrientRotationToMovement = true;
	M->RotationRate = FRotator(0, 300, 0);
	M->MaxAcceleration = 700.f;
	M->BrakingDecelerationWalking = 900.f;
	// Birbirlerine yol verirler.
	M->bUseRVOAvoidance = true;
	M->AvoidanceConsiderationRadius = 160.f;
	GetMesh()->SetRelativeLocationAndRotation(FVector(0, 0, -89), FRotator(0, -90, 0));
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Look = CreateDefaultSubobject<UKDLookComponent>(TEXT("Look"));
	Umbrella = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Umbrella"));
	Umbrella->SetupAttachment(GetCapsuleComponent());
	Umbrella->SetRelativeLocation(FVector(28, 14, 30));
	Umbrella->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Umbrella->SetVisibility(false);
}

void AKDNpc::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AKDNpc, Id, COND_InitialOnly);
	DOREPLIFETIME(AKDNpc, State);
	DOREPLIFETIME(AKDNpc, bInside);
	DOREPLIFETIME(AKDNpc, bSeated);
	DOREPLIFETIME(AKDNpc, Partner);
	DOREPLIFETIME(AKDNpc, Held);
	DOREPLIFETIME(AKDNpc, Line);
	DOREPLIFETIME(AKDNpc, LineSerial);
}

const FKDNpcDef* AKDNpc::GetDef() const { return FKDNpcData::Get().Npc(Id); }

const TCHAR* AKDNpc::StateName(EKDNpcState S)
{
	static const TCHAR* N[] = { TEXT("boşta"), TEXT("yürüyor"), TEXT("çalışıyor"), TEXT("konuşuyor"), TEXT("yemekte"), TEXT("molada"), TEXT("alışverişte"), TEXT("eve dönüyor"), TEXT("uyuyor"), TEXT("bakıyor") };
	return N[int32(S)];
}

void AKDNpc::BeginPlay()
{
	Super::BeginPlay();
	Look->Setup(GetMesh());
	if (!Id.IsNone()) { Dress(); }
	if (HasAuthority())
	{
		SpawnDefaultController();
		// Hepsi ayni karede dusunmesin.
		ThinkIn = (GetTypeHash(Id.ToString()) % 100) * 0.003f;
	}
}

void AKDNpc::OnRep_Id() { if (HasActorBegunPlay()) { Dress(); } }

void AKDNpc::Dress()
{
	const FKDNpcDef* D = GetDef();
	if (!D) { return; }
	Look->Anim.Seed = (GetTypeHash(Id.ToString()) % 1000) * 0.037f;
	Look->Apply(D->Look, D->Outfit);
	if (UStaticMesh* M = KDModel(TEXT("SM_Semsiye"))) { Umbrella->SetStaticMesh(M); Umbrella->SetMaterial(0, KDMaterial(TEXT("M_Arduvaz"))); }
	OnRep_Inside();
}

void AKDNpc::OnRep_Inside()
{
	SetActorHiddenInGame(bInside);
	GetCapsuleComponent()->SetCollisionEnabled(bInside ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
}

void AKDNpc::OnRep_Line() { LineAt = GetWorld()->GetTimeSeconds(); }
bool AKDNpc::IsLineFresh() const { return !Line.IsEmpty() && GetWorld()->GetTimeSeconds() - LineAt < 2.5 + Line.Len() * 0.05; }

FVector AKDNpc::FocusPoint() const { return GetActorLocation() + FVector(0, 0, bSeated ? 15.f : 58.f); }

FTransform AKDNpc::HoldTransform() const
{
	FVector P = GetActorLocation() + GetActorForwardVector() * 47.f;
	P.Z += 24.f;
	return FTransform(GetActorRotation(), P);
}

float AKDNpc::PlayerDistance() const
{
	float Best = 1.e6f;
	for (TActorIterator<AKDCharacter> It(GetWorld()); It; ++It) { Best = FMath::Min(Best, float(FVector::Dist(It->GetActorLocation(), GetActorLocation()))); }
	return Best;
}

// --- Etkilesim ve konusma

FString AKDNpc::Prompt(const AKDCharacter& Who, bool& bOk) const
{
	bOk = false;
	const FKDNpcDef* D = GetDef();
	if (!D || bInside) { return FString(); }
	if (const AKDCrate* C = Who.GetHeld())
	{
		if (AKDNpcDirector::OrderFor(*C, *this) || GameOf(this)->Biz->OrderFor(*C, Id)) { bOk = true; return FString::Printf(TEXT("%s: paketi teslim et"), *D->Name); }
		return FString::Printf(TEXT("%s: \"Önce elindekini bırak.\""), *D->Name);
	}
	// Partner agdan gelir, boylece konuk da dolu oldugunu gorur.
	const AKDCharacter* Busy = Cast<AKDCharacter>(Partner);
	if (Busy && Busy != &Who && State == EKDNpcState::Konusuyor)
	{
		bOthersWait = true;
		return FString::Printf(TEXT("%s şu an %s ile konuşuyor"), *D->Name, Busy->GetPlayerState() ? *Busy->GetPlayerState()->GetPlayerName() : TEXT("başkası"));
	}
	bOk = true;
	return FString::Printf(TEXT("%s, %s: konuş"), *D->Name, *D->Title);
}

FString AKDNpc::TalkerName() const { return Talker && Talker->GetPlayerState() ? Talker->GetPlayerState()->GetPlayerName() : FString(); }

void AKDNpc::Use(AKDCharacter& Who)
{
	AKDPlayerState* PS = Who.GetPlayerState<AKDPlayerState>();
	const FKDNpcDef* D = GetDef();
	AKDNpcDirector* Dir = AKDNpcDirector::Get(GetWorld());
	if (!PS || !D || !Dir) { return; }
	// Paketi alirken getirene doner.
	if (Who.GetHeld()) { Dir->Deliver(Who, *this); Chat(&Who, 5.f); return; }
	if (Talker && Talker != &Who) { return; }
	Talker = &Who;
	Partner = &Who;
	State = EKDNpcState::Konusuyor;
	TalkIdle = 0.f;
	bOthersWait = false;
	StopWalk();
	// Selamlama eski iliskiye gore secilir, sonra tanisiklik islenir.
	const FString Hello = KDTalk::Pick(D->Greet, *PS, Id);
	const FKDClock C = GameOf(this)->GetClock();
	FKDRel& R = PS->Edit().Rel(Id);
	if (R.LastDay != C.Day) { ++R.Known; }
	R.LastDay = C.Day; R.LastMinute = C.Minute;
	ShowTalk(Who, Hello, TEXT("ana"));
	ForceNetUpdate();
}

void AKDNpc::ShowTalk(AKDCharacter& Who, const FString& Text, FName Node)
{
	const FKDNpcDef* D = GetDef();
	const AKDPlayerState* PS = Who.GetPlayerState<AKDPlayerState>();
	TArray<FString> Texts;
	Offered.Reset();
	for (int32 i = 0; i < D->Choices.Num() && Offered.Num() < 9; ++i)
	{
		const FKDChoice& C = D->Choices[i];
		if (C.Node != Node || !KDTalk::Check(C.If, *PS, Id)) { continue; }
		Offered.Add(i);
		Texts.Add(KDTalk::Fill(C.Text, *PS, Id));
	}
	Bark(Text);
	// Secenekler sunucudan gelir: istemci eski veriyle yanlis secenek gostermez.
	Who.ClientOpenTalk(this, Text, Offered, Texts);
}

void AKDNpc::Choose(AKDCharacter& Who, int32 Choice)
{
	AKDPlayerState* PS = Who.GetPlayerState<AKDPlayerState>();
	const FKDNpcDef* D = GetDef();
	if (!PS || !D || Talker != &Who || !Offered.Contains(Choice)) { return; }
	const FKDChoice& C = D->Choices[Choice];
	TalkIdle = 0.f;
	// Ayni anda baskasi is almis olabilir: kosul secim aninda yeniden bakilir.
	if (!KDTalk::Check(C.If, *PS, Id)) { ShowTalk(Who, TEXT("Geç kaldın, durum değişti."), TEXT("ana")); return; }
	FString Reply = KDTalk::Pick(C.Say, *PS, Id), Why;
	for (const FString& A : C.Do)
	{
		if (!KDTalk::Do(A, &Who, *PS, Id, Why)) { ShowTalk(Who, Why.IsEmpty() ? FString(TEXT("Şimdi olmaz.")) : Why, TEXT("ana")); return; }
	}
	if (C.Goto == TEXT("bitir"))
	{
		Bark(Reply);
		Who.ClientCloseTalk(this, Reply);
		EndTalk(&Who);
	}
	else { ShowTalk(Who, Reply, C.Goto); }
}

void AKDNpc::EndTalk(const AKDCharacter* Who)
{
	if (Talker != Who) { return; }
	Talker = nullptr;
	Partner = nullptr;
	Offered.Reset();
	ForceNetUpdate();
}

void AKDNpc::Bark(const FString& Text)
{
	if (Text.IsEmpty()) { return; }
	Line = Text;
	++LineSerial;
	OnRep_Line();
	UE_LOG(LogTemp, Display, TEXT("NPC SOZ %s: %s"), *Id.ToString(), *Text);
}

bool AKDNpc::NoticeWeather(const FString& Text, float Delay)
{
	ThinkIn = 0.f;
	if (Text.IsEmpty() || bInside || State == EKDNpcState::Uyuyor) { return false; }
	WeatherLine = Text; WeatherIn = Delay;
	return true;
}

bool AKDNpc::CanSee(const AActor& T) const
{
	const AKDGameState* GS = GameOf(this);
	if (bInside || !GS) { return false; }
	const FVector Eye = GetActorLocation() + FVector(0, 0, 70), To = T.GetActorLocation() + FVector(0, 0, 40) - Eye;
	const float M = GS->GetClock().Minute;
	const float Range = 1500.f * (1.f - 0.5f * GS->GetFog()) * (GS->GetRain() > 0.6f ? 0.6f : 1.f) * (M > 1200.f ? 0.6f : 1.f);
	if (To.Size() > Range || FVector::DotProduct(To.GetSafeNormal(), GetActorForwardVector()) < 0.5f) { return false; }
	FHitResult Hit;
	FCollisionQueryParams Q;
	Q.AddIgnoredActor(this);
	Q.AddIgnoredActor(&T);
	if (const AKDCharacter* C = Cast<AKDCharacter>(&T)) { if (C->GetHeld()) { Q.AddIgnoredActor(C->GetHeld()); } }
	return !GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + To, ECC_Visibility, Q);
}

void AKDNpc::React(const FVector& At, FName Event, const FString& Fallback)
{
	const FKDNpcDef* D = GetDef();
	if (!D || bInside || Talker || State == EKDNpcState::Uyuyor) { return; }
	ReactLine = Fallback;
	if (const FKDReact* R = D->React.FindByPredicate([Event](const FKDReact& X) { return X.Event == Event; }))
	{
		if (!R->Lines.IsEmpty()) { ReactLine = R->Lines[LineSerial % R->Lines.Num()]; }
	}
	ReactAt = At;
	// Sosyal olan hemen, icine kapanik olan gec doner: ayni olaya ayni anda bakmazlar.
	ReactIn = 0.2f + 0.13f * (10 - D->Traits.Social);
}

bool AKDNpc::IsFreeToChat() const { return bArrived && !bInside && !Talker && ReactLeft <= 0.f && ReactIn < 0.f && ChatLeft <= 0.f && !Held && State != EKDNpcState::Uyuyor; }

// --- Karar

AKDNpc::FGoal AKDNpc::Wanted()
{
	const FKDNpcDef* D = GetDef();
	const AKDGameState* GS = GameOf(this);
	const FKDClock C = GS->GetClock();
	const FKDNpcData& Data = FKDNpcData::Get();
	for (const FKDWorldEvent& E : Data.City.WorldEvents) { if (E.Npc == Id && E.IsOn(C.Day, C.Minute)) { return { E.Place, E.Act, E.Id }; } }

	FGoal G;
	const FKDRoutineRow* Row = nullptr;
	for (const FKDRoutineRow& R : D->Routine) { if (R.Fits(C.Day) && (!Row || R.Minute <= C.Minute)) { Row = &R; } }
	if (Row) { G = { Row->Place, Row->Act, NAME_None }; }

	if (GS->Biz->WorksNow(Id)) { G = { TEXT("Depo7.Isci"), EKDAct::Calis, TEXT("isci") }; }

	// Hava: cesur olan yagmura daha uzun dayanir. Girip cikmasin diye esikte pay var.
	const FKDPlaceDef* P = Data.Place(G.Place);
	const float Limit = 0.45f + 0.05f * D->Traits.Courage - (bSheltered ? 0.12f : 0.f);
	bSheltered = P && !P->Inside && G.Act != EKDAct::Ev && G.Act != EKDAct::Uyu && GS->GetRain() >= Limit;
	if (bSheltered) { return { D->Shelter, EKDAct::Mola, TEXT("yagmur") }; }
	return G;
}

void AKDNpc::SetGoal(const FGoal& G)
{
	AKDNpcDirector* Dir = AKDNpcDirector::Get(GetWorld());
	GoalPlace = G.Place; GoalAct = G.Act; GoalWhy = G.Why;
	bArrived = false; bGoing = true; Tries = 0; GiveUpLeft = 0.f; ChatLeft = 0.f; Packed = 0;
	if (Held) { Held->DropAt(GetActorLocation() + GetActorForwardVector() * 60.f - FVector(0, 0, 72), GetActorRotation().Yaw); Held = nullptr; }
	Package = nullptr;
	LeaveStation();
	StopWalk();
	FKDSpot S;
	if (Dir && Dir->Reserve(*this, G.Place, S)) { Target = S.World(); TargetYaw = S.Yaw; }
	else { Target = GetActorLocation(); TargetYaw = GetActorRotation().Yaw; }
	const FString Label = G.Why.IsNone() ? FString() : TEXT(" (") + G.Why.ToString() + TEXT(")");
	UE_LOG(LogTemp, Display, TEXT("NPC HEDEF %s -> %s%s %s"), *Id.ToString(), *GoalPlace.ToString(), *Label, *GameOf(this)->GetClock().TimeText());
}

void AKDNpc::Arrive()
{
	bArrived = true;
	StopWalk();
	bFace = true;
	FaceYaw = TargetYaw;
	const FKDPlaceDef* P = FKDNpcData::Get().Place(GoalPlace);
	const bool bHome = GoalAct == EKDAct::Ev || GoalAct == EKDAct::Uyu;
	bSeated = P && P->Sit && !bHome;
	if (bSeated) { SetActorLocationAndRotation(FVector(Target.X, Target.Y, GetActorLocation().Z), FRotator(0, TargetYaw, 0)); GetCharacterMovement()->bOrientRotationToMovement = false; }
	SetInside(bHome);
	UE_LOG(LogTemp, Display, TEXT("NPC VARDI %s %s %s"), *Id.ToString(), *GoalPlace.ToString(), *GameOf(this)->GetClock().TimeText());
}

void AKDNpc::SetInside(bool bNew)
{
	if (bInside == bNew) { return; }
	bInside = bNew;
	OnRep_Inside();
	GetCharacterMovement()->SetComponentTickEnabled(!bInside);
	ForceNetUpdate();
}

void AKDNpc::Snap()
{
	if (Talker) { Talker->ClientCloseTalk(this, FString()); EndTalk(Talker); }
	ReactLeft = ChatLeft = 0.f; ReactIn = -1.f;
	SetGoal(Wanted());
	SetInside(false);
	SetVirtual(false);
	const FKDPlaceDef* Home = FKDNpcData::Get().Place(GetDef()->Home);
	if (GameOf(this)->GetClock().Minute < 425.f && Home && GoalPlace != Home->Id)
	{
		// Sabah herkes evinden cikar, ise isinlanmaz.
		SetActorLocationAndRotation(Home->Spots[0].World() + FVector(0, 0, 3), FRotator(0, Home->Spots[0].Yaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
		return;
	}
	SetActorLocationAndRotation(Target + FVector(0, 0, 3), FRotator(0, TargetYaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
	GetCharacterMovement()->StopMovementImmediately();
	Arrive();
}

void AKDNpc::Think(float Dt)
{
	const FKDNpcDef* D = GetDef();
	const AKDGameState* GS = GameOf(this);
	if (!D || !GS) { return; }

	if (Talker || Partner)
	{
		TalkIdle += Dt;
		const bool bGone = !IsValid(Talker) || FVector::Dist(Talker->GetActorLocation(), GetActorLocation()) > AKDInteractable::ServerReach + 100.f;
		if (Talker && (bGone || TalkIdle > (bOthersWait ? 20.f : 60.f)))
		{
			if (IsValid(Talker)) { Talker->ClientCloseTalk(this, FString()); }
			EndTalk(Talker);
		}
		else if (!Talker && ChatLeft <= 0.f) { Partner = nullptr; }
	}
	if (Talker)
	{
		StopWalk();
		State = EKDNpcState::Konusuyor;
		if (!bSeated) { bFace = true; FaceYaw = (Talker->GetActorLocation() - GetActorLocation()).Rotation().Yaw; }
		return;
	}

	if (WeatherIn >= 0.f && (WeatherIn -= Dt) < 0.f && !Talker && !IsChatting()) { Bark(WeatherLine); }
	if (ReactIn >= 0.f && (ReactIn -= Dt) < 0.f) { ReactLeft = 2.5f; Bark(ReactLine); }
	if (ReactLeft > 0.f)
	{
		ReactLeft -= Dt;
		StopWalk();
		State = EKDNpcState::Tepki;
		// Cekingen olan isine bakar gibi yapar.
		if (!bSeated && D->Traits.Courage >= 4) { bFace = true; FaceYaw = (ReactAt - GetActorLocation()).Rotation().Yaw; }
		if (ReactLeft <= 0.f && bArrived) { FaceYaw = TargetYaw; }
		return;
	}

	const FGoal G = Wanted();
	if (G.Place != GoalPlace || G.Act != GoalAct || G.Why != GoalWhy)
	{
		SetGoal(G);
		for (const FKDWorldEvent& E : FKDNpcData::Get().City.WorldEvents) { if (E.Id == G.Why && E.Npc == Id) { Bark(E.Say); } }
	}
	if (GiveUpLeft > 0.f) { GiveUpLeft -= Dt; State = EKDNpcState::Bosta; return; }

	if (!bArrived)
	{
		if (bInside) { SetInside(false); }
		if (bSeated) { bSeated = false; GetCharacterMovement()->bOrientRotationToMovement = true; }
		bFace = false;
		State = GoalAct == EKDAct::Ev || GoalAct == EKDAct::Uyu ? EKDNpcState::EveDonuyor : EKDNpcState::Yuruyor;
		if (WalkTo(Target, Dt)) { Arrive(); }
		return;
	}
	if (ChatLeft > 0.f)
	{
		ChatLeft -= Dt;
		Partner = ChatWith;
		if (ChatLeft <= 0.f || !IsValid(ChatWith)) { ChatLeft = 0.f; Partner = nullptr; ChatWith = nullptr; FaceYaw = TargetYaw; }
		else if (!bSeated) { bFace = true; FaceYaw = (ChatWith->GetActorLocation() - GetActorLocation()).Rotation().Yaw; }
		State = EKDNpcState::Konusuyor;
		return;
	}
	if (GoalWhy == TEXT("isci")) { WorkerTick(Dt); return; }
	static const EKDNpcState ByAct[] = { EKDNpcState::Uyuyor, EKDNpcState::Uyuyor, EKDNpcState::Calisiyor, EKDNpcState::Mola, EKDNpcState::Yemek, EKDNpcState::Alisveris, EKDNpcState::Bosta };
	State = GoalAct == EKDAct::Ev ? EKDNpcState::Bosta : ByAct[int32(GoalAct)];
}

void AKDNpc::LeaveStation() { if (IsValid(Station)) { Station->Leave(this); } Station = nullptr; }

/** Depo 7: yerdeki malzemeyi rafa tasir, masada paket hazirlar, biten paketi rafa koyar. Gorevi oyuncu verir. */
void AKDNpc::WorkerTick(float Dt)
{
	const AKDGameState* GS = GameOf(this);
	UKDBusinessComponent* Biz = GS->Biz;
	FKDEmployee* E = Biz->Employee(Id);
	const FKDNpcDef* D = GetDef();
	if (!E) { return; }
	State = EKDNpcState::Calisiyor;
	E->LastWorkDay = GS->GetClock().Day;
	if (LiftLeft > 0.f) { LiftLeft -= Dt; return; }
	if (RestLeft > 0.f) { RestLeft -= Dt; E->Fatigue = FMath::Max(0.f, E->Fatigue - 3.f * Dt); State = EKDNpcState::Mola; return; }

	if (Held)
	{
		AKDShelf* S = Biz->FreeShelf(GetActorLocation());
		if (!S) { Held->DropAt(GetActorLocation() + GetActorForwardVector() * 60.f - FVector(0, 0, 72), 0.f); Held = nullptr; Package = nullptr; RestLeft = 10.f; return; }
		FVector Front = S->GetActorTransform().TransformPosition(FVector(105, 0, 0));
		Front.Z = Target.Z;
		bFace = false;
		if (!WalkTo(Front, Dt, 40.f)) { return; }
		bFace = true; FaceYaw = (S->GetActorLocation() - GetActorLocation()).Rotation().Yaw;
		const FString What = Held->ItemText();
		Held->PutOn(*S, S->FreeSlot());
		Held = nullptr; Package = nullptr;
		++Packed;
		E->Fatigue = FMath::Min(100.f, E->Fatigue + 5.f);
		LiftLeft = 0.8f;
		// Yorulan uzun mola verir; caliskan olan arada az oyalanir.
		RestLeft = E->Fatigue >= 60.f ? 12.f : 0.3f * (10 - D->Traits.Diligence);
		Biz->Touch();
		UE_LOG(LogTemp, Display, TEXT("NPC PAKET %s %d: %s"), *Id.ToString(), Packed, *What);
		return;
	}
	if (IsValid(Station))
	{
		if (Station->Worker == this) { bFace = true; FaceYaw = (Station->GetActorLocation() - GetActorLocation()).Rotation().Yaw; return; }
		AKDCrate* Out = Station->GetOutput();
		Station = nullptr;
		if (Out) { Out->TakeBy(*this); Held = Out; LiftLeft = 1.f; return; }
	}
	if (!Package || !IsValid(Package) || Package->GetCarrier() || Package->GetShelf()) { Package = E->Duty < 2 && Biz->FreeShelf(GetActorLocation()) ? Biz->NextLoose(GetActorLocation()) : nullptr; }
	if (Package)
	{
		const FVector To = Package->GetActorLocation();
		bFace = false;
		if (!WalkTo(FVector(To.X + 80.f, To.Y, Target.Z), Dt, 40.f)) { return; }
		bFace = true; FaceYaw = (To - GetActorLocation()).Rotation().Yaw;
		Package->TakeBy(*this);
		Held = Package;
		LiftLeft = 1.2f;
		return;
	}
	const FName Next = Biz->NextProduct(*E);
	AKDStation* Free = Next.IsNone() || !Biz->FreeShelf(GetActorLocation()) ? nullptr : Biz->FreeStation(GetActorLocation());
	if (Free)
	{
		FVector Front = Free->Front();
		Front.Z = Target.Z;
		bFace = false;
		if (!WalkTo(Front, Dt, 30.f)) { return; }
		FString Why;
		if (Biz->StartJob(*Free, *this, Next, Why)) { Station = Free; }
		return;
	}
	if (WalkTo(Target, Dt)) { bFace = true; FaceYaw = TargetYaw; } else { bFace = false; }
}

// --- Yurume

void AKDNpc::SetVirtual(bool bNew)
{
	if (bVirtual == bNew) { return; }
	bVirtual = bNew;
	GetCharacterMovement()->SetComponentTickEnabled(!bNew);
}

void AKDNpc::StopWalk()
{
	if (!bWalking) { return; }
	bWalking = false;
	if (AAIController* A = Cast<AAIController>(GetController())) { A->StopMovement(); }
	SetVirtual(false);
}

bool AKDNpc::Fail(const FVector& Dest)
{
	StopWalk();
	StillFor = 0.f;
	if (++Tries < 3) { GiveUpLeft = 0.5f; return false; }
	Tries = 0;
	const FKDPlaceDef* P = FKDNpcData::Get().Place(GoalPlace);
	UE_LOG(LogTemp, Warning, TEXT("NPC TAKILDI %s hedef %s x=%.1f y=%.1f"), *Id.ToString(), *GoalPlace.ToString(), GetActorLocation().X / 100, -GetActorLocation().Y / 100);
	if (PlayerDistance() > 2500.f)
	{
		++Rescues;
		SetActorLocation(Dest + FVector(0, 0, 3), false, nullptr, ETeleportType::TeleportPhysics);
		return true;
	}
	// Goren var: isinlanmaz. Biraz bekler, varsa yedek yere yonelir.
	GiveUpLeft = 12.f;
	FKDSpot S;
	AKDNpcDirector* Dir = AKDNpcDirector::Get(GetWorld());
	if (P && !P->Alt.IsNone() && Dir && Dir->Reserve(*this, P->Alt, S)) { Target = S.World(); TargetYaw = S.Yaw; }
	return false;
}

bool AKDNpc::WalkTo(const FVector& Dest, float Dt, float Accept)
{
	const FVector Here = GetActorLocation();
	if (FVector::Dist2D(Here, Dest) <= Accept && FMath::Abs(Here.Z - Dest.Z) < 160.f) { StopWalk(); return true; }
	const AKDGameState* GS = GameOf(this);
	const FKDNpcDef* D = GetDef();
	float Speed = D->WalkSpeed * (GS->GetRain() > 0.6f ? 1.3f : 1.f) * (1.f - 0.15f * GS->GetFog()) * FMath::Max(1.f, GS->ClockSpeed);
	if (Held) { Speed *= 0.8f; }
	if (GoalWhy == TEXT("isci")) { Speed *= 0.75f + 0.05f * D->Traits.Diligence; }

	const bool bFar = PlayerDistance() > (bVirtual ? FarOff : FarOn);
	if (!bWalking || bFar != bVirtual || !WalkDest.Equals(Dest, 10.f))
	{
		UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
		if (!Nav || !Nav->GetDefaultNavDataInstance() || Nav->IsNavigationBuildInProgress()) { return false; }
		if (!WalkDest.Equals(Dest, 10.f)) { Progress = Here; StillFor = 0.f; BlockedFor = 0.f; }
		StopWalk();
		WalkDest = Dest;
		if (bFar)
		{
			const UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(this, Here, Dest, this);
			if (!Path || !Path->IsValid() || Path->IsPartial()) { return Fail(Dest); }
			FarPath = Path->PathPoints;
			SetVirtual(true);
		}
		else
		{
			AAIController* A = Cast<AAIController>(GetController());
			if (!A || A->MoveToLocation(Dest, Accept * 0.6f, false, true, true, false, nullptr, false) == EPathFollowingRequestResult::Failed) { return Fail(Dest); }
		}
		bWalking = true;
	}

	if (bVirtual)
	{
		float Step = Speed * Dt;
		FVector At = Here - FVector(0, 0, 90);
		while (Step > 0.f && !FarPath.IsEmpty())
		{
			const float L = FVector::Dist(At, FarPath[0]);
			if (L <= Step) { At = FarPath[0]; FarPath.RemoveAt(0); Step -= L; }
			else { At += (FarPath[0] - At).GetSafeNormal() * Step; Step = 0.f; }
		}
		SetActorLocationAndRotation(At + FVector(0, 0, 90), FRotator(0, (At - Here + FVector(0, 0, 90)).Rotation().Yaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
		if (FarPath.IsEmpty()) { StopWalk(); return FVector::Dist2D(GetActorLocation(), Dest) < 120.f || Fail(Dest); }
		return false;
	}

	// Onundeki oyuncuya once durur, bir bucuk saniye sonra yanindan gecer.
	bool bBlocked = false;
	const FVector Ahead = GetVelocity().Size2D() > 20.f ? GetVelocity().GetSafeNormal2D() : GetActorForwardVector();
	for (TActorIterator<AKDCharacter> It(GetWorld()); It; ++It)
	{
		const FVector To = It->GetActorLocation() - Here;
		bBlocked |= To.Size() < 130.f && FVector::DotProduct(To.GetSafeNormal2D(), Ahead) > 0.6f;
	}
	BlockedFor = bBlocked ? BlockedFor + Dt : 0.f;
	if (BlockedFor > 1.5f) { GhostLeft = 2.5f; }
	GhostLeft -= Dt;
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, GhostLeft > 0.f ? ECR_Ignore : ECR_Block);
	GetCharacterMovement()->MaxWalkSpeed = bBlocked && GhostLeft <= 0.f ? 1.f : Speed;
	OpenDoors();

	StillFor = FVector::Dist2D(Here, Progress) > 40.f || bBlocked ? 0.f : StillFor + Dt;
	if (StillFor == 0.f) { Progress = Here; }
	if (StillFor > 2.f) { GhostLeft = 2.f; }
	if (StillFor > 5.f) { return Fail(Dest); }
	const AAIController* A = Cast<AAIController>(GetController());
	if (A && A->GetMoveStatus() == EPathFollowingStatus::Idle) { bWalking = false; }
	return false;
}

void AKDNpc::OpenDoors()
{
	// Onundeki 1,8 metrelik cizgi kapidan geciyorsa acar: yanindan gectigi kapiyi acmaz.
	const FVector Here = GetActorLocation(), Ahead = Here + GetVelocity().GetSafeNormal2D() * 180.f;
	for (TActorIterator<AKDDoor> It(GetWorld()); It; ++It)
	{
		FVector P = It->FocusPoint();
		if (FMath::Abs(P.Z - Here.Z) > 200.f) { continue; }
		P.Z = Here.Z;
		if (FMath::PointDistToSegment(P, Here, Ahead) < It->Width * 50.f + 20.f) { It->PassNpc(*this); }
	}
}

void AKDNpc::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority())
	{
		ThinkGap += DeltaSeconds;
		if ((ThinkIn -= DeltaSeconds) <= 0.f)
		{
			const float Dist = PlayerDistance();
			ThinkIn = Dist < 2000.f ? 0.1f : Dist < FarOff ? 0.3f : 1.f;
			Think(ThinkGap);
			ThinkGap = 0.f;
		}
		if (bFace && !bVirtual)
		{
			FRotator R = GetActorRotation();
			R.Yaw = FMath::FixedTurn(float(R.Yaw), FaceYaw, 220.f * DeltaSeconds);
			SetActorRotation(R);
		}
	}
	if (bInside) { return; }

	// --- Goruntu, her makinede
	FKDAnimInput& A = Look->Anim;
	const FVector Vel = GetVelocity();
	A.Speed = bSeated ? 0.f : Vel.Size2D();
	KDFootstep(*this, StepLeft, A.Speed * DeltaSeconds);
	if (A.Speed > 5.f) { A.Direction = FRotator::NormalizeAxis(Vel.Rotation().Yaw - GetActorRotation().Yaw); }
	A.Sit = bSeated ? 1.f : 0.f;
	A.Talk = State == EKDNpcState::Konusuyor && IsLineFresh() ? 1.f : 0.f;
	A.Eat = State == EKDNpcState::Yemek ? 1.f : 0.f;
	A.Work = State == EKDNpcState::Calisiyor && !Held && A.Speed < 10.f ? 1.f : 0.f;
	// Molada arada bir telefona bakar. Baslangic ani kisiden kisiye degisir.
	A.Phone = State == EKDNpcState::Mola && FMath::Fmod(GetWorld()->GetTimeSeconds() + A.Seed * 7.f, 24.f) < 9.f ? 1.f : 0.f;
	const AKDGameState* GS = GameOf(this);
	const FKDNpcDef* D = GetDef();
	const bool bUmbrella = D && GS && D->Umbrella && GS->GetRain() > 0.08f && Look->IsExposed() && !Held && !bSeated;
	A.Umbrella = bUmbrella ? 1.f : 0.f;
	Look->bCovered = bUmbrella;
	if (Umbrella->IsVisible() != bUmbrella) { Umbrella->SetVisibility(bUmbrella); }
	A.bHands = Held != nullptr;
	if (Held) { Held->Grips(A.HandL, A.HandR); }
	if (bUmbrella) { A.HandR = Umbrella->GetComponentLocation(); }

	const AActor* At = Partner;
	if (!At && State != EKDNpcState::Uyuyor)
	{
		float Best = 420.f;
		for (TActorIterator<AKDCharacter> It(GetWorld()); It; ++It)
		{
			const float X = FVector::Dist(It->GetActorLocation(), GetActorLocation());
			if (X < Best) { Best = X; At = *It; }
		}
	}
	A.bLookAt = At != nullptr;
	if (const APawn* P = Cast<APawn>(At)) { A.LookAt = P->GetPawnViewLocation(); }
}
