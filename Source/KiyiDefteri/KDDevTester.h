#pragma once
#include "GameFramework/Actor.h"
#include "KDRoutes.h"
#include "KDLook.h"
#include "KDDevTester.generated.h"

class AKDCharacter;

/** -RouteTest: butun guzergahlari gercek karakterle yurur, plana %15'ten uzaksa hata koduyla cikar.
 *  -InputTest: gercek tus ve fare olaylariyla kontrolleri sinar.
 *  -Shots: belirli noktalardan ekran goruntusu alir. */
/** Vitrin bedeni: yalnizca -LookTest acar. */
UCLASS()
class AKDDummy : public AActor
{
	GENERATED_BODY()
public:
	AKDDummy();
	virtual void Tick(float DeltaSeconds) override;
	UPROPERTY() TObjectPtr<class USkeletalMeshComponent> Mesh;
	UPROPERTY() TObjectPtr<UKDLookComponent> Look;
	UPROPERTY() TObjectPtr<class AKDCrate> Crate;
	FKDAnimInput Pose;
};

UCLASS()
class AKDDevTester : public AActor
{
	GENERATED_BODY()
public:
	AKDDevTester();
	virtual void Tick(float DeltaSeconds) override;
	static bool IsWanted();
protected:
	/** -PlayTest, -LoadTest, -CoopTest: gercek tuslarla oynanan senaryolar. */
	struct FStep { FString Name; TFunction<void()> Begin; TFunction<bool()> Done; float Limit; };
	void TickSteps(AKDCharacter& Pawn, float DeltaSeconds);
	void BuildPlay(AKDCharacter& Pawn);
	void BuildLoad(AKDCharacter& Pawn);
	void BuildCoop(AKDCharacter& Pawn);
	void BuildLook();
	/** Ekonomi ve isletme: kira, ekipman, uretim, siparis, calisan, gun sonu. */
	void BuildBiz(AKDCharacter& Pawn);
	/** Sehir yasami: A-H senaryolari, siparis, calisan, sohbet. */
	void BuildNpc(AKDCharacter& Pawn);
	/** Cevre, isik ve hava. Atmosphere/KDAtmosTest.cpp */
	void BuildAtmos(AKDCharacter& Pawn);
	/** Tamirhane ve lokanta vardiyalari. Work/KDWorkTest.cpp */
	void BuildWork(AKDCharacter& Pawn);
	/** Triportor. Work/KDRideTest.cpp */
	void BuildRide(AKDCharacter& Pawn);
	/** Gece devriyesi. NPC/KDPatrolTest.cpp */
	void BuildPatrol(AKDCharacter& Pawn);
	/** Kayit, gece ve isletmenin seyrek halleri. Work/KDSafeTest.cpp */
	void BuildSafe(AKDCharacter& Pawn);
	bool KDMaterialOk() const;
	void Press(const FKey& Key, bool bHold = false);
	void AimAt(const FVector& Point);
	void Add(const FString& Name, TFunction<void()> Begin, TFunction<bool()> Done, float Limit = 6.f);
	void GoTo(const FString& Name, TArray<FVector2D> Path, bool bRun = false);
	void UseIt(const FString& Name, TFunction<AActor*()> Find, TFunction<bool()> Done, float Limit = 6.f);
	void Shot(const FString& Name);
	bool Walk();
	TArray<FStep> Steps;
	TArray<FVector2D> Way;
	TArray<FKey> Held;
	FString Mode;
	int32 Who = 0;
	float StepTime = 0.f;
	TArray<float> Frames;
	bool bStepBegun = false;
	void TickRoutes(AKDCharacter& Pawn, float DeltaSeconds);
	void TickInput(AKDCharacter& Pawn, float DeltaSeconds);
	void TickShots(AKDCharacter& Pawn, float DeltaSeconds);
	bool PlaceAt(AKDCharacter& Pawn, const FVector2D& Metres) const;

	bool bShots = false;
	bool bInput = false;
	FVector Before = FVector::ZeroVector;
	FRotator LookBefore = FRotator::ZeroRotator;
	TArray<FKDRoute> Routes;
	int32 Index = 0;
	int32 Next = 0;
	double Elapsed = 0.0;
	double Wait = 0.0;
	double Pause = 0.0;
	int32 Failures = 0;
	bool bTaken = false;
};
