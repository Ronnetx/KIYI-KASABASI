#include "Business/KDEconomy.h"
#include "KDGameState.h"
#include "KDPlayerState.h"
#include "Net/UnrealNetwork.h"

UKDEconomyComponent::UKDEconomyComponent() { SetIsReplicatedByDefault(true); }

void UKDEconomyComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UKDEconomyComponent, Log);
	DOREPLIFETIME(UKDEconomyComponent, Days);
}

AKDGameState* UKDEconomyComponent::State() const { return CastChecked<AKDGameState>(GetOwner()); }

const TCHAR* UKDEconomyComponent::KindName(EKDMoney K)
{
	static const TCHAR* N[] = { TEXT("Diğer"), TEXT("Maaş"), TEXT("Prim"), TEXT("Görev"), TEXT("Yaşam"), TEXT("Borç"), TEXT("Satış"), TEXT("Malzeme"), TEXT("Kira"), TEXT("Ekipman"), TEXT("Gündelik"), TEXT("Bakım"), TEXT("Geliştirme"), TEXT("Ortak yatırdı"), TEXT("Ortağa ödendi") };
	return N[FMath::Clamp(int32(K), 0, int32(EKDMoney::Sayi) - 1)];
}

bool UKDEconomyComponent::TakeKey(const FString& Key)
{
	if (Key.IsEmpty()) { return true; }
	if (Keys.Contains(Key)) { UE_LOG(LogTemp, Display, TEXT("PARA tekrar reddedildi: %s"), *Key); return false; }
	if (Keys.Num() >= 500) { Keys.RemoveAt(0, 100); }
	Keys.Add(Key);
	return true;
}

FKDTx UKDEconomyComponent::Make(const FString& Account, EKDMoney Kind, int32 Amount, int32 Balance, const FString& Note)
{
	const FKDClock C = State()->GetClock();
	FKDTx T;
	T.Id = NextId++; T.Day = BookDay ? BookDay : C.Day; T.Minute = C.Minute; T.Account = Account; T.Kind = Kind; T.Amount = Amount; T.Balance = Balance; T.Note = Note;
	UE_LOG(LogTemp, Display, TEXT("PARA %s: %+d (%s, %s), bakiye %d"), Account.IsEmpty() ? TEXT("SIRKET") : *Account, Amount, KindName(Kind), *Note, Balance);
	return T;
}

FKDDaySum& UKDEconomyComponent::Sum(int32 Day)
{
	if (FKDDaySum* S = Days.FindByPredicate([Day](const FKDDaySum& X) { return X.Day == Day; })) { return *S; }
	if (Days.Num() >= 7) { Days.RemoveAt(0); }
	FKDDaySum& S = Days.AddDefaulted_GetRef();
	S.Day = Day;
	S.By.SetNumZeroed(int32(EKDMoney::Sayi));
	S.Balance = State()->Till;
	return S;
}

bool UKDEconomyComponent::Personal(AKDPlayerState& PS, EKDMoney Kind, int32 Amount, const FString& Note, const FString& Key)
{
	if (!GetOwner()->HasAuthority() || PS.Get().Money + Amount < 0 || !TakeKey(Key)) { return false; }
	if (Amount == 0) { return true; }
	FKDRecord& R = PS.Edit();
	R.Money += Amount;
	if (R.Log.Num() >= 20) { R.Log.RemoveAt(0); }
	R.Log.Add(Make(PS.GetPlayerName(), Kind, Amount, R.Money, Note));
	return true;
}

bool UKDEconomyComponent::Company(EKDMoney Kind, int32 Amount, const FString& Note, const FString& Key)
{
	AKDGameState* GS = State();
	if (!GS->HasAuthority() || GS->Till + Amount < 0 || !TakeKey(Key)) { return false; }
	if (Amount == 0) { return true; }
	GS->Till += Amount;
	if (Log.Num() >= 60) { Log.RemoveAt(0); }
	Log.Add(Make(FString(), Kind, Amount, GS->Till, Note));
	FKDDaySum& S = Sum(Log.Last().Day);
	S.By.SetNumZeroed(int32(EKDMoney::Sayi));
	S.By[int32(Kind)] += Amount;
	S.Balance = GS->Till;
	GS->ForceNetUpdate();
	return true;
}

bool UKDEconomyComponent::Transfer(AKDPlayerState& PS, int32 Amount)
{
	if (Amount == 0 || PS.Get().Money - Amount < 0 || State()->Till + Amount < 0) { return false; }
	const EKDMoney K = Amount > 0 ? EKDMoney::Yatirim : EKDMoney::Cekim;
	return Personal(PS, K, -Amount, Amount > 0 ? TEXT("şirkete yatırdın") : TEXT("şirket kasasından pay")) && Company(K, Amount, PS.GetPlayerName());
}
