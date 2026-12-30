#pragma once
#include "KDLook.h"
#include "KDNpcData.generated.h"

/** Content/Data/NPC icindeki JSON dosyalarinin karsiligi. Kurallar.json ortak tablolar, diger her dosya bir NPC'dir.
 *  Alan adlari JSON anahtarlariyla aynidir. Yeni NPC icin yeni dosya yeter, kod degismez. */

UENUM()
enum class EKDAct : uint8 { Ev, Uyu, Calis, Mola, Ye, Alisveris, Bekle };

/** Harita metresi: x dogu, y kuzey, z zemin. Yaw Unreal derecesi: 0 dogu, 90 guney, 180 bati, -90 kuzey. */
USTRUCT()
struct FKDSpot
{
	GENERATED_BODY()
	UPROPERTY() float X = 0.f;
	UPROPERTY() float Y = 0.f;
	UPROPERTY() float Z = 0.f;
	UPROPERTY() float Yaw = 0.f;
	/** Ayakta duran bedenin merkezi, dunya santimetresi. */
	FVector World() const { return FVector(X * 100.f, -Y * 100.f, Z * 100.f + 90.f); }
};

USTRUCT()
struct FKDPlaceDef
{
	GENERATED_BODY()
	UPROPERTY() FName Id;
	UPROPERTY() TArray<FKDSpot> Spots;
	UPROPERTY() bool Inside = false;
	UPROPERTY() bool Sit = false;
	/** Doluysa veya ulasilamiyorsa gidilecek yer. */
	UPROPERTY() FName Alt;
};

USTRUCT()
struct FKDRoutineRow
{
	GENERATED_BODY()
	/** hepsi, haftaici, haftasonu veya gun adi: pazartesi ... pazar */
	UPROPERTY() FString Days = TEXT("hepsi");
	UPROPERTY() FString At;
	UPROPERTY() FName Place;
	UPROPERTY() EKDAct Act = EKDAct::Bekle;
	float Minute = 0.f;
	bool Fits(int32 Day) const;
};

/** Kosulu tutan ilk satir kullanilir. */
USTRUCT()
struct FKDLine
{
	GENERATED_BODY()
	UPROPERTY() TArray<FString> If;
	UPROPERTY() FString Text;
};

USTRUCT()
struct FKDChoice
{
	GENERATED_BODY()
	/** Secenegin gorundugu dal. Konusma "ana" dalinda acilir. */
	UPROPERTY() FName Node = TEXT("ana");
	UPROPERTY() TArray<FString> If;
	UPROPERTY() FString Text;
	UPROPERTY() TArray<FKDLine> Say;
	UPROPERTY() TArray<FString> Do;
	/** Sonraki dal. "bitir" konusmayi kapatir. */
	UPROPERTY() FName Goto = TEXT("ana");
};

/** 0-10. Oyun icinde degismez. */
USTRUCT()
struct FKDTraits
{
	GENERATED_BODY()
	UPROPERTY() int32 Honesty = 5;
	UPROPERTY() int32 Patience = 5;
	UPROPERTY() int32 Social = 5;
	UPROPERTY() int32 Risk = 5;
	UPROPERTY() int32 Diligence = 5;
	UPROPERTY() int32 Courage = 5;
	UPROPERTY() int32 TrustEase = 5;
};

USTRUCT()
struct FKDReact
{
	GENERATED_BODY()
	UPROPERTY() FName Event;
	UPROPERTY() TArray<FString> Lines;
};

USTRUCT()
struct FKDNpcDef
{
	GENERATED_BODY()
	UPROPERTY() FName Id;
	UPROPERTY() FString Name;
	UPROPERTY() FString Title;
	UPROPERTY() int32 Age = 30;
	UPROPERTY() FKDLook Look;
	UPROPERTY() EKDOutfit Outfit = EKDOutfit::Kendi;
	UPROPERTY() FName Home;
	/** Siddetli yagmurda siginacagi kapali yer. */
	UPROPERTY() FName Shelter;
	UPROPERTY() bool Umbrella = true;
	UPROPERTY() float WalkSpeed = 165.f;
	UPROPERTY() int32 StartTrust = 40;
	UPROPERTY() FKDTraits Traits;
	UPROPERTY() TArray<FKDRoutineRow> Routine;
	UPROPERTY() TArray<FKDLine> Greet;
	UPROPERTY() TArray<FKDChoice> Choices;
	UPROPERTY() TArray<FKDReact> React;
};

USTRUCT()
struct FKDEventDef
{
	GENERATED_BODY()
	UPROPERTY() FName Id;
	/** Defterde gorunen kisa ad. */
	UPROPERTY() FString Text;
	UPROPERTY() int32 Trust = 0;
	UPROPERTY() int32 Respect = 0;
	/** 1-5. Agirligi 5 olan unutulmaz, 3 ve ustu dedikodu olur. */
	UPROPERTY() int32 Weight = 1;
	/** Goren ucuncu kisiler de ogrenir. */
	UPROPERTY() bool Seen = false;
	/** Sesi duyulan uzaklik, metre. Duyan donup bakar ama kimin yaptigini bilmez. */
	UPROPERTY() float Hear = 0.f;
	/** Risk almaya yatkin NPC (6+) bunu dert etmez. */
	UPROPERTY() bool Illegal = false;
};

USTRUCT()
struct FKDRank
{
	GENERATED_BODY()
	UPROPERTY() FString Name;
	UPROPERTY() int32 Pay = 90;
	UPROPERTY() TArray<FKDLine> Needs;
};

USTRUCT()
struct FKDDecision
{
	GENERATED_BODY()
	UPROPERTY() FName Id;
	UPROPERTY() TArray<FString> If;
	UPROPERTY() FString Text;
	UPROPERTY() TArray<FString> Do;
};

USTRUCT()
struct FKDOrderDef
{
	GENERATED_BODY()
	UPROPERTY() FName Id;
	UPROPERTY() FString Name;
	UPROPERTY() FName Giver;
	UPROPERTY() FName To;
	/** Kolinin duracagi yer. */
	UPROPERTY() FName From;
	UPROPERTY() FString Where;
	UPROPERTY() int32 Pay = 40;
	UPROPERTY() FString Due = TEXT("21.00");
	UPROPERTY() int32 DueDays = 0;
	UPROPERTY() bool Illegal = false;
	float DueMinute = 0.f;
};

/** Sehir olayi: belli gunlerde bir NPC'nin programini degistirir. */
USTRUCT()
struct FKDWorldEvent
{
	GENERATED_BODY()
	UPROPERTY() FName Id;
	UPROPERTY() int32 Day = 1;
	/** 0: tek sefer, 7: her hafta. */
	UPROPERTY() int32 Every = 0;
	UPROPERTY() FString At = TEXT("07.00");
	UPROPERTY() int32 Minutes = 60;
	UPROPERTY() FName Npc;
	UPROPERTY() FName Place;
	UPROPERTY() EKDAct Act = EKDAct::Calis;
	UPROPERTY() FString Say;
	float Minute = 0.f;
	bool IsOn(int32 InDay, float InMinute) const;
};

USTRUCT()
struct FKDChat
{
	GENERATED_BODY()
	UPROPERTY() FName A;
	/** Bos: herkes. */
	UPROPERTY() FName B;
	/** Yer adinin basi, orn. Lokanta. Bos: her yer. */
	UPROPERTY() FString Place;
	/** Sirayla: A, B, A, B ... */
	UPROPERTY() TArray<FString> Lines;
};

USTRUCT()
struct FKDCityDef
{
	GENERATED_BODY()
	UPROPERTY() FName Manager;
	UPROPERTY() TArray<FKDPlaceDef> Places;
	UPROPERTY() TArray<FKDEventDef> Events;
	UPROPERTY() TArray<FKDRank> Ranks;
	UPROPERTY() TArray<FKDDecision> Decisions;
	UPROPERTY() TArray<FKDOrderDef> Orders;
	UPROPERTY() TArray<FKDWorldEvent> WorldEvents;
	UPROPERTY() TArray<FKDChat> Chats;
};

struct FKDNpcData
{
	FKDCityDef City;
	TArray<FKDNpcDef> Npcs;
	TArray<FString> Errors;

	static const FKDNpcData& Get();
	const FKDNpcDef* Npc(FName Id) const { return Npcs.FindByPredicate([Id](const FKDNpcDef& D) { return D.Id == Id; }); }
	const FKDPlaceDef* Place(FName Id) const { return City.Places.FindByPredicate([Id](const FKDPlaceDef& D) { return D.Id == Id; }); }
	const FKDEventDef* Event(FName Id) const { return City.Events.FindByPredicate([Id](const FKDEventDef& D) { return D.Id == Id; }); }
	const FKDOrderDef* Order(FName Id) const { return City.Orders.FindByPredicate([Id](const FKDOrderDef& D) { return D.Id == Id; }); }
	const FKDRank& Rank(int32 i) const { return City.Ranks[FMath::Clamp(i, 0, City.Ranks.Num() - 1)]; }
	/** "00.30" gibi gece saatleri gunun devami sayilir (1470). */
	static float ParseTime(const FString& T);
private:
	void Load();
	void Verify();
};
