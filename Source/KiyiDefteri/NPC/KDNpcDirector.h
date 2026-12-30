#pragma once
#include "GameFramework/Actor.h"
#include "NPC/KDNpcData.h"
#include "NPC/KDRelation.h"
#include "KDNpcDirector.generated.h"

class AKDCharacter;
class AKDCrate;
class AKDNpc;
class AKDPlayerState;

/** Yalnizca sunucuda yasar. NPC'leri kurar, yer ayirir, olaylari ilgili NPC'ye iletir, siparisleri ve isletmeyi yurutur.
 *  Olay tabanlidir: bir sey olunca Report cagrilir, NPC'ler surekli etraflarini taramaz. */
UCLASS()
class AKDNpcDirector : public AActor
{
	GENERATED_BODY()
public:
	AKDNpcDirector();
	static AKDNpcDirector* Get(const UWorld* W);
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Olay: Direct yasar ve tam etkilenir, gorenler yarim, duyanlar yalnizca bakar. */
	void Report(AKDPlayerState* PS, FName Event, FName Direct = NAME_None);
	/** Vardiya sonunda yoneticinin karari. Soyledigi metni doner. */
	FString Judge(AKDPlayerState& PS);

	bool TakeOrder(AKDPlayerState& PS, FName Id, FString& Why);
	void Deliver(AKDCharacter& Who, AKDNpc& To);
	/** Bu koli bu NPC'nin bekledigi acik siparis mi? Istemcide de calisir. */
	static const FKDOrderDef* OrderFor(const AKDCrate& C, const AKDNpc& To);

	/** Bos nokta ayirir, doluysa yedek yere gecer. */
	bool Reserve(AKDNpc& N, FName Place, FKDSpot& Out);
	/** Yeni sabah, isletme gun sonu ve ise gelmeyenler. */
	void CloseDay(int32 Day);
	void SnapAll();
	/** Hava durumu degisti: herkes planini hemen yeniden dusunur, disarida olan bir sey soyler. */
	void HandleWeather(FName Old, FName New);
	AKDNpc* Find(FName Id) const;
	const TArray<TObjectPtr<AKDNpc>>& All() const { return Npcs; }

protected:
	void Learn(AKDPlayerState& PS, AKDNpc& N, const FKDEventDef& E, EKDHow How);
	void TickOrders();
	void TickSocial(float Dt);
	void TickWorld();
	void SpawnOrderCrate(const FKDOrderDef& O);
	void DropOrderCrate(FName Id);
	void Gossip(AKDNpc& A, AKDNpc& B);

	UPROPERTY() TArray<TObjectPtr<AKDNpc>> Npcs;
	TMap<FName, TPair<FName, int32>> Taken;
	TSet<FName> ActiveEvents;
	struct FTalk { TWeakObjectPtr<AKDNpc> A, B; int32 Chat = 0, Line = 0; float Next = 0.f; };
	TArray<FTalk> Talks;
	TMap<FName, double> ChatAfter;
	int32 LastDay = 0, ChatTurn = 0;
	float LastMinute = 0.f, Slow = 0.f;
	bool bStarted = false;
};
