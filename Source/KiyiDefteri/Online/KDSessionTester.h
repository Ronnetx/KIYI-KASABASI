#pragma once
#include "GameFramework/Actor.h"
#include "KDSessionTester.generated.h"

/** -OturumTest=Kuran|Konuk|Donen|Fazla|Resim: ana menuden baslayip ayrilmaya kadar oturum akisi.
 *  Harita degistikce yeniden kurulur, kaldigi adimi UKDSession hatirlar. */
UCLASS()
class AKDSessionTester : public AActor
{
	GENERATED_BODY()
public:
	AKDSessionTester();
	virtual void Tick(float DeltaSeconds) override;
	static bool IsWanted();
protected:
	struct FStep { FString Name; TFunction<void()> Begin; TFunction<bool()> Done; float Limit; };
	void Build();
	void Add(const FString& Name, TFunction<void()> Begin, TFunction<bool()> Done, float Limit = 10.f) { Steps.Add({ Name, MoveTemp(Begin), MoveTemp(Done), Limit }); }
	void Shot(const TCHAR* Name, float Wait = 2.f);
	bool Has(const TCHAR* Part) const;
	bool Pick(const TCHAR* Part);
	bool InGame() const;
	bool InMenu() const;
	class AKDHUD* Hud() const;
	class AKDGameState* State() const;
	class AKDPlayerState* Mine() const;
	class AKDPlayerState* Named(const TCHAR* Name) const;
	double Age() const;
	TArray<FStep> Steps;
	FString Role;
	bool bShot = false;
};
