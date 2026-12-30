#pragma once
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "KDLook.h"
#include "KDProps.h"
#include "KDCharacter.generated.h"

class AKDNpc;
class AKDStation;
class AKDStock;
class AKDRepair;
class AKDTrike;
class AKDPatrol;
struct FKDTrikeMove;
enum class EKDBizCmd : uint8;
enum class EKDTeamCmd : uint8;
class UCameraComponent;
class USpringArmComponent;
class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

/** Hizlar 02 ve 05'ten: yuru 3, kos 4,5, yuklu 2, merdivende yuklu 1,2, comelerek 1,5 m/sn. */
UCLASS()
class UKDMovement : public UCharacterMovementComponent
{
	GENERATED_BODY()
public:
	virtual float GetMaxSpeed() const override;
	virtual bool CanAttemptJump() const override;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;
	virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;
	bool IsOnStairs() const;
	/** Kosma istegi. Hareketle birlikte sunucuya gider, bu yuzden konukta ziplama olmaz. */
	bool bWantsRun = false;
};

UCLASS()
class AKDCharacter : public ACharacter
{
	GENERATED_BODY()
public:
	AKDCharacter(const FObjectInitializer& Init);
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
	virtual void PawnClientRestart() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;

	bool IsLoaded() const { return bLoaded || Held; }
	/** Yalnizca yuruyus testi: kolisiz de yuklu hizla yurutur. */
	void SetLoaded(bool bNew) { bLoaded = bNew; }
	/** Kaldirma, uyku veya tezgah sirasinda yurunmez. */
	bool IsBusy() const;
	bool IsSleeping() const { return Bed != nullptr; }

	AKDCrate* GetHeld() const { return Held; }
	void SetHeld(AKDCrate* C);
	void PlaceOnShelf(AKDShelf& Shelf, int32 Slot);
	void DropHeld();
	/** Elindeki tabak veya parca kullanildi: yok olur. */
	void ConsumeHeld();
	FTransform HoldTransform() const;
	/** Sunucu. nullptr uyandirir. */
	void SetSleeping(AKDBed* InBed);
	void SetWorking(bool bNew);
	/** Her makinede: araca oturur ya da iner. Yalnizca AKDTrike cagirir. */
	void SetRide(AKDTrike* T);
	AKDTrike* GetRide() const { return Ride; }
	void SendRide(AKDTrike* T, const FKDTrikeMove& M);
	void SendCrash(AKDTrike* T) { ServerCrash(T); }

	AActor* GetFocus() const { return Focus; }
	FString GetFocusText() const { return FocusText; }
	bool IsFocusOk() const { return bFocusOk; }
	UKDLookComponent* GetLook() const { return Look; }
	bool IsShoulderView() const { return bShoulder; }

	void SendChoice(AKDNpc* F, int32 C) { ServerChoose(F, C); }
	void SendBiz(EKDBizCmd Cmd, const FString& Arg = FString(), int32 Num = 0) { ServerBiz(Cmd, Arg, Num); }
	void SendTeam(EKDTeamCmd Cmd) { ServerTeam(Cmd); }
	void SendProduce(AKDStation* S, FName Product) { ServerProduce(S, Product); }
	bool IsWorking() const { return bWorking; }
	/** Elinde ekipman kolisi var ve onune kurabilir mi bakiyor. */
	bool IsPlacing() const { return bPlacing; }
	void SendEndTalk(AKDNpc* F) { ServerEndTalk(F); }
	void SendLook(const FKDLook& L) { ServerSetLook(L); }
	void SendName(const FString& N) { ServerSetBusinessName(N); }
	void SendStopWork() { ServerStopWork(); }
	void SendSave() { ServerSave(); }
	void ApplySettings();

	UFUNCTION(Client, Reliable) void ClientTell(const FString& Text);
	/** Secenekler sunucuda secilir, istemci yalnizca gosterir. */
	UFUNCTION(Client, Reliable) void ClientOpenTalk(AKDNpc* F, const FString& Line, const TArray<int32>& Ids, const TArray<FString>& Texts);
	UFUNCTION(Client, Reliable) void ClientCloseTalk(AKDNpc* F, const FString& Line);
	UFUNCTION(Client, Reliable) void ClientOpenWardrobe();
	UFUNCTION(Client, Reliable) void ClientOpenNaming();
	UFUNCTION(Client, Reliable) void ClientOpenBook(bool bBusiness);
	UFUNCTION(Client, Reliable) void ClientOpenStation(AKDStation* S);
	UFUNCTION(Client, Reliable) void ClientOpenStock(AKDStock* S);
	UFUNCTION(Client, Reliable) void ClientOpenRepair(AKDRepair* R);
	UFUNCTION(Client, Reliable) void ClientOpenPatrol(AKDPatrol* G);
	UFUNCTION(Server, Reliable) void ServerAnswer(AKDPatrol* G, uint8 Choice);
	void SendAnswer(AKDPatrol* G, int32 Choice) { ServerAnswer(G, uint8(Choice)); }
	void SendTake(AKDStock* S, FName Item) { ServerTake(S, Item); }

	/** Test: sunucuda oyuncuyu tasir. Dagitim surumunde bostur. */
	UFUNCTION(Server, Reliable) void ServerDevPlace(FVector Where, float Yaw);
	UFUNCTION(Exec) void KDZaman(float Speed);
	UFUNCTION(Exec) void KDYagmur(float Amount);
	UFUNCTION(Exec) void KDSis(float Amount);
	/** acik, parcali, kapali, hafif, siddetli, sis, firtina. "takvim": haftalik havaya doner. */
	UFUNCTION(Exec) void KDHava(FName State);
	/** Hazir sahne: yagmurlu_gece, acik_gun, firtina, sisli_sabah. */
	UFUNCTION(Exec) void KDSahne(FName Scene);
	/** 0-3. */
	UFUNCTION(Exec) void KDKalite(int32 Level);
	UFUNCTION(Server, Reliable) void ServerDevSky(FName State, FName Scene);

	float MouseSpeed = 1.f;
	float ViewAngle = 85.f;

protected:
	void Move(const FInputActionValue& Value);
	void LookAround(const FInputActionValue& Value);
	void Interact();
	void CreateInput();
	void FindFocus();
	void UpdateAnim(float DeltaSeconds);
	void UpdateView();
	class AKDHUD* Screen() const;

	UFUNCTION(Server, Reliable) void ServerInteract(AActor* Target);
	UFUNCTION(Server, Reliable) void ServerDrop();
	UFUNCTION(Server, Reliable) void ServerWake();
	UFUNCTION(Server, Reliable) void ServerSkipPhase();
	UFUNCTION(Server, Reliable) void ServerChoose(AKDNpc* F, int32 Choice);
	UFUNCTION(Server, Reliable) void ServerEndTalk(AKDNpc* F);
	UFUNCTION(Server, Reliable) void ServerBiz(EKDBizCmd Cmd, const FString& Arg, int32 Num);
	UFUNCTION(Server, Reliable) void ServerTeam(EKDTeamCmd Cmd);
	UFUNCTION(Server, Reliable) void ServerProduce(AKDStation* S, FName Product);
	UFUNCTION(Server, Reliable) void ServerInstall();
	UFUNCTION(Server, Unreliable) void ServerRide(AKDTrike* T, const FKDTrikeMove& M);
	UFUNCTION(Server, Reliable) void ServerCrash(AKDTrike* T);
	UFUNCTION(Server, Reliable) void ServerLeaveRide(const FKDTrikeMove& Last);
	UFUNCTION(Server, Reliable) void ServerTake(AKDStock* S, FName Item);
	void UpdateGhost();
	UFUNCTION(Server, Reliable) void ServerDevFog(float Amount);
	UFUNCTION(Server, Reliable) void ServerSetLook(FKDLook L);
	UFUNCTION(Server, Reliable) void ServerSetBusinessName(const FString& Name);
	UFUNCTION(Server, Reliable) void ServerStopWork();
	UFUNCTION(Server, Reliable) void ServerSave();
	UFUNCTION(Server, Reliable) void ServerDevWorld(float Speed, float RainAmount);
	UFUNCTION() void OnRep_Bed();

	UPROPERTY(Replicated) TObjectPtr<AKDCrate> Held;
	UPROPERTY(ReplicatedUsing = OnRep_Bed) TObjectPtr<AKDBed> Bed;
	UPROPERTY(Replicated) bool bWorking = false;
	/** Kaldirma ve birakma suresi, sunucu saatiyle. */
	UPROPERTY(Replicated) float BusyUntil = 0.f;

	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USpringArmComponent> Arm;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> ShoulderCamera;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UKDLookComponent> Look;
	/** Ekipman onizlemesi, yalnizca kendi ekraninda. */
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Ghost;
	FName GhostItem;

	UPROPERTY() TObjectPtr<UInputMappingContext> Mapping;
	UPROPERTY() TObjectPtr<UInputAction> MoveAction;
	UPROPERTY() TObjectPtr<UInputAction> LookAction;
	UPROPERTY() TArray<TObjectPtr<UInputAction>> Buttons;
	UPROPERTY() TObjectPtr<AKDTrike> Ride;
	float StepLeft = 0.f;
	UPROPERTY() TObjectPtr<AActor> Focus;
	/** Birakilan koli rafa varana kadar eller onu izler. */
	UPROPERTY() TObjectPtr<AKDCrate> Following;

	bool bLoaded = false, bPlacing = false, bShoulder = false, bFocusOk = false, bViewReady = false;
	FString FocusText;
	float LastYaw = 0.f, TurnYaw = 0.f, FollowLeft = 0.f, TiredShown = 0.f;
	bool bTurning = false;
};
