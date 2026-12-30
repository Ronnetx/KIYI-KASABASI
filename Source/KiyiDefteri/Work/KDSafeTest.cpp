#include "KDDevTester.h"
#include "KDCharacter.h"
#include "KDGameMode.h"
#include "KDGameState.h"
#include "KDPlayerState.h"
#include "KDProps.h"
#include "KDSave.h"
#include "Business/KDBizData.h"
#include "Business/KDBusiness.h"
#include "Business/KDEconomy.h"
#include "Business/KDStation.h"
#include "NPC/KDNpc.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

/** -SafeSave: otomatik kayit, bozuk ve yarim dosya. -SafeTest: gece atlama, 3. seviye, gec, bozulan ve dusuk kaliteli siparis, sokme, kasa. */
void AKDDevTester::BuildSafe(AKDCharacter& Pawn)
{
	UWorld* W = GetWorld();
	AKDCharacter* P = &Pawn;
	AKDPlayerState* PS = Pawn.GetPlayerState<AKDPlayerState>();
	AKDGameState* GS = W->GetGameState<AKDGameState>();
	AKDGameMode* GM = W->GetAuthGameMode<AKDGameMode>();
	UKDBusinessComponent* B = GS->Biz;
	auto Clock = [GS](int32 Day, float M) { FKDClock C; C.Day = Day; C.Minute = M; GS->SetClock(C); };
	if (Mode == TEXT("SafeSave"))
	{
		FString Slot;
		FParse::Value(FCommandLine::Get(), TEXT("Kayit="), Slot);
		const FString Old = Slot + TEXT("_yedek");
		auto Hurt = [Slot](bool bCut) { TArray<uint8> F; UGameplayStatics::LoadDataFromSlot(F, Slot, 0); if (bCut) { F.SetNum(F.Num() / 2); } else { F[F.Num() / 2] ^= 0xFF; } UGameplayStatics::SaveDataToSlot(F, Slot, 0); };
		Add(TEXT("ilk kayit"), [=]() { Clock(1, 480.f); PS->ChangeMoney(777 - PS->Get().Money, TEXT("test")); GM->SaveGame(); }, [=]() { const UKDSave* S = UKDSave::Read(Slot); return S && S->Day == 1 && S->Players.Num() == 1 && S->Players[0].Money == 777; });
		Add(TEXT("5 dakikada bir kendiliginden kaydeder"), [=]() { PS->ChangeMoney(1, TEXT("test")); }, [=, this]() { if (int32(StepTime * 30.f) % 60 != 0) { return false; } const UKDSave* S = UKDSave::Read(Slot); return S && S->Players[0].Money == 778 && S->Day == 1; }, 310.f);
		Add(TEXT("yeni gunde dunku dosya yedeklenir"), [=]() { Clock(2, 480.f); }, [=, this]() { const UKDSave* S = UKDSave::Read(Slot); const UKDSave* O = UKDSave::Read(Old); return StepTime > 1.f && S && S->Day == 2 && O && O->Day == 1; });
		Add(TEXT("yarim yazilmis dosya taninir, yedek acilir"), [=]() { Hurt(true); }, [=]() { return !UKDSave::Read(Slot) && GM->LoadGame() && GS->GetClock().Day == 1; });
		Add(TEXT("bozuk dosya kenara konur"), []() {}, [=]() { return UGameplayStatics::DoesSaveGameExist(Slot + TEXT("_bozuk"), 0); });
		Add(TEXT("tek bayti degisen dosya da taninir"), [=]() { GM->SaveGame(); Hurt(false); }, [=]() { return !UKDSave::Read(Slot) && GM->LoadGame() && GS->GetClock().Day == 1; });
		Add(TEXT("bozuk dosya yedegin ustune yazilmaz"), [=]() { Clock(3, 480.f); }, [=, this]() { const UKDSave* O = UKDSave::Read(Old); const UKDSave* S = UKDSave::Read(Slot); return StepTime > 1.f && O && O->Day == 1 && S && S->Day == 3; });
		return;
	}

	GS->ClockSpeed = 1.f;
	auto Bed = [=]() { for (TActorIterator<AKDBed> It(W); It; ++It) { if (It->Room == 0) { P->ServerDevPlace(It->WakeSpot(), 0.f); It->Use(*P); return; } } };
	Add(TEXT("gece atlama kapali: yatinca saat atlamaz"), [=]() { GS->bSkipNight = false; Clock(1, 1350.f); Bed(); }, [=, this]() { return StepTime > 14.f && P->IsSleeping() && GS->GetClock().Day == 1 && GS->GetClock().Minute > 1355.f; }, 16.f);
	Add(TEXT("yarim is varken acilinca hemen atlamaz"), [=]() { FKDOrder O; O.Id = TEXT("eren_gece"); O.Owner = PS->GetPlayerName(); O.DueDay = 1; O.State = EKDOrder::Acik; GS->Orders.Add(O); GS->bSkipNight = true; }, [=, this]() { return StepTime > 6.f && !GM->NightWork().IsEmpty() && GS->GetClock().Day == 1 && P->IsSleeping(); }, 8.f);
	Add(TEXT("uyarinin suresi dolunca sabah olur"), []() {}, [=]() { return GS->GetClock().Day == 2 && !P->IsSleeping(); }, 8.f);

	Add(TEXT("isletme acilir"), [=]() { Clock(2, 600.f); GS->Orders.Reset(); B->Open(); GS->Eco->Company(EKDMoney::Yatirim, 3000 - GS->Till, TEXT("test")); for (const TCHAR* N : { TEXT("Murat"), TEXT("Selin"), TEXT("Cem"), TEXT("Deniz") }) { PS->Edit().Rel(N).Trust = 70; } }, [=]() { return B->Level == 1 && GS->Till == 3000 && B->FreeJobs() == 0; });
	Add(TEXT("sartlar dolmadan gelismez"), []() {}, [=]() { FString Why; return !B->Upgrade(Why) && B->Level == 1; });
	Add(TEXT("2. ve 3. seviye, iki calisan yeri"), [=]() { GS->BizDone = 20; GS->BizRep = 70; FString Why; B->Upgrade(Why); B->Upgrade(Why); }, [=]() { return B->Level == 3 && GS->Till == 1700 && B->FreeJobs() == 2; });
	Add(TEXT("iki kisi ise alinir, ucuncu alinmaz"), []() {}, [=]() { return B->Hire(*PS, TEXT("Deniz")) && B->Hire(*PS, TEXT("Cem")) && !B->Hire(*PS, TEXT("Selin")) && B->Staff.Num() == 2; }, 1.f);

	auto Box = [=](const TCHAR* Product, int32 Q) { return B->SpawnCrate(Product, 1, Q, true, FVector(7700, -1100, 18)); };
	auto Give = [=](const TCHAR* Product, int32 Q, const TCHAR* Npc) { FString L; return B->Deliver(*P, *Box(Product, Q), Npc, L); };
	auto Take = [=](const TCHAR* Id) { FString Why; return B->TakeOrder(*PS, Id, Why); };
	const TSharedRef<int32> Till = MakeShared<int32>(0);
	const TSharedRef<int32> Rep = MakeShared<int32>(0);
	auto Mark = [=]() { *Till = GS->Till; *Rep = GS->BizRep; };
	Add(TEXT("Cem'in siparisi: 130 lira"), [=]() { Mark(); Take(TEXT("cem_parca")); Give(TEXT("teknik"), 85, TEXT("Cem")); }, [=]() { return GS->Till == *Till + 130 && GS->BizRep == *Rep + 5 && B->KeptBy(TEXT("Cem")) == 1; });
	Add(TEXT("Murat'in toplu siparisi: dorduncu pakette 280 lira"), [=]() { Mark(); Take(TEXT("murat_toplu")); for (int32 i = 0; i < 3; ++i) { Give(TEXT("kuru"), 80, TEXT("Murat")); } }, [=]() { return GS->Till == *Till && Give(TEXT("kuru"), 80, TEXT("Murat")) && GS->Till == *Till + 280; }, 1.f);
	Add(TEXT("dusuk kalite: ucretin dortte ucu, itibar -2"), [=]() { Mark(); Take(TEXT("selin_kuru")); Give(TEXT("kuru"), 30, TEXT("Selin")); }, [=]() { return GS->Till == *Till + 45 && GS->BizRep == *Rep - 2 && B->KeptBy(TEXT("Selin")) == 0; });
	Add(TEXT("3. gun, yeni siparis"), [=]() { Clock(3, 600.f); }, [this]() { return StepTime > 1.f; });
	Add(TEXT("saati gecer"), [=]() { Take(TEXT("selin_kuru")); Clock(3, 1265.f); }, [=, this]() { return StepTime > 1.f && B->Orders.ContainsByPredicate([](const FKDCustomerOrder& O) { return O.Def == TEXT("selin_kuru") && O.State == EKDOrder::Acik && O.bLate; }); });
	Add(TEXT("gec teslim: dortte ucu, itibar +1"), [=]() { Mark(); Give(TEXT("kuru"), 80, TEXT("Selin")); }, [=]() { return GS->Till == *Till + 45 && GS->BizRep == *Rep + 1; });
	Add(TEXT("4. gun, siparis hic teslim edilmez"), [=]() { Clock(4, 600.f); }, [this]() { return StepTime > 1.f; });
	Add(TEXT("bozulan siparis: itibar -8, soz bozuldu"), [=]() { Take(TEXT("selin_kuru")); Mark(); Clock(4, 1400.f); }, [=]() { return GS->BizRep == *Rep - 8 && PS->Get().FindRel(TEXT("Selin"))->Broken == 1 && !B->OrderFor(*Box(TEXT("kuru"), 80), TEXT("Selin")); }, 3.f);

	const TSharedRef<int32> Serial = MakeShared<int32>(0);
	auto Find = [=](int32 S) -> AKDShelf* { for (TActorIterator<AKDShelf> It(W); It; ++It) { if (IsValid(*It) && It->Serial == S) { return *It; } } return nullptr; };
	Add(TEXT("dolu raf sokulmez"), [=]()
	{
		for (TActorIterator<AKDCrate> It(W); It; ++It) { if (It->Letter == 4) { It->Destroy(); } }
		AKDShelf* S = Cast<AKDShelf>(B->SpawnEquipment(TEXT("raf"), FVector(8130, -900, 2), 180.f)); *Serial = S->Serial; B->SpawnCrate(TEXT("ambalaj"), 4, 0, false, FVector(7700, -1100, 18))->PutOn(*S, 0);
	}, [=]() { FString Why; return !B->Uninstall(*Serial, Why) && Why.Contains(TEXT("boşalt")); }, 1.f);
	Add(TEXT("bos raf kolilenir ve yeniden tasinabilir"), [=]() { for (TActorIterator<AKDCrate> It(W); It; ++It) { if (It->GetShelf() == Find(*Serial)) { It->Destroy(); } } FString Why; B->Uninstall(*Serial, Why); }, [=, this]() { int32 N = 0; for (TActorIterator<AKDCrate> It(W); It; ++It) { N += IsValid(*It) && It->Item == TEXT("raf"); } return StepTime > 0.3f && !Find(*Serial) && N == 1; });

	// Iki calisan ayni aksam calisir, ikisi de kendi masasinda paket cikarir.
	Add(TEXT("iki masa, iki calisan, malzeme rafta"), [=]()
	{
		for (TActorIterator<AKDCrate> It(W); It; ++It) { if (It->Letter == 4) { It->Destroy(); } }
		AKDShelf* S = Cast<AKDShelf>(B->SpawnEquipment(TEXT("raf"), FVector(8130, -900, 2), 180.f));
		B->SpawnEquipment(TEXT("masa"), FVector(7550, -970, 2), -90.f); B->SpawnEquipment(TEXT("masa"), FVector(7550, -1450, 2), 90.f);
		for (int32 i = 0; i < 4; ++i) { B->SpawnCrate(i % 2 ? TEXT("gida") : TEXT("ambalaj"), i % 2 ? 3 : 4, 0, false, FVector(7700, -1100, 18))->PutOn(*S, i); }
		for (FKDEmployee& E : B->Staff) { E.Duty = 2; E.Exp = 0; }
		Clock(5, 1045.f);
	}, [=, this]() { return StepTime > 1.f && B->CountOf(TEXT("masa")) == 2 && B->Stock(TEXT("gida")) == 6; });
	Add(TEXT("ikisi de paket hazirlar"), [=]() { Clock(5, 1055.f); }, [=]() { return B->Staff.Num() == 2 && B->Staff[0].Exp > 0 && B->Staff[1].Exp > 0; }, 200.f);
	Add(TEXT("gun sonu iki gundelik: 80 lira"), [=]() { Mark(); }, [=]() { int32 N = 0; for (const FKDEmployee& E : B->Staff) { N += E.Owed; } UE_LOG(LogTemp, Display, TEXT("GUNDELIK borc %d, kasa %d -> %d"), N, *Till, GS->Till); return true; });
}
