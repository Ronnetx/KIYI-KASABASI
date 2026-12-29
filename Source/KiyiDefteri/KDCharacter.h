#pragma once
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "KDLook.h"
#include "KDProps.h"
#include "KDCharacter.generated.h"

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
	FTransform HoldTransform() const;
	/** Sunucu. nullptr uyandirir. */
	void SetSleeping(AKDBed* InBed);
	void SetWorking(bool bNew);

	AKDInteractable* GetFocus() const { return Focus; }
	FString GetFocusText() const { return FocusText; }
	bool IsFocusOk() const { return bFocusOk; }
	UKDLookComponent* GetLook() const { return Look; }
	bool IsShoulderView() const { return bShoulder; }

	void SendChoice(AKDForeman* F, EKDTalk C) { ServerChoose(F, uint8(C)); }
	void SendEndTalk(AKDForeman* F) { ServerEndTalk(F); }
	void SendLook(const FKDLook& L) { ServerSetLook(L); }
	void SendName(const FString& N) { ServerSetBusinessName(N); }
	void SendStopWork() { ServerStopWork(); }
	void SendSave() { ServerSave(); }
	void ApplySettings();

	UFUNCTION(Client, Reliable) void ClientTell(const FString& Text);
	UFUNCTION(Client, Reliable) void ClientOpenTalk(AKDForeman* F, const FString& Line);
	UFUNCTION(Client, Reliable) void ClientAnswer(AKDForeman* F, const FString& Line, bool bKeep);
	UFUNCTION(Client, Reliable) void ClientOpenWardrobe();
	UFUNCTION(Client, Reliable) void ClientOpenNaming();
	UFUNCTION(Client, Reliable) void ClientOpenBook(bool bBusiness);

	/** Test: sunucuda oyuncuyu tasir. Dagitim surumunde bostur. */
	UFUNCTION(Server, Reliable) void ServerDevPlace(FVector Where, float Yaw);
	UFUNCTION(Exec) void KDZaman(float Speed);
	UFUNCTION(Exec) void KDYagmur(float Amount);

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

	UFUNCTION(Server, Reliable) void ServerInteract(AKDInteractable* Target);
	UFUNCTION(Server, Reliable) void ServerDrop();
	UFUNCTION(Server, Reliable) void ServerWake();
	UFUNCTION(Server, Reliable) void ServerSkipPhase();
	UFUNCTION(Server, Reliable) void ServerChoose(AKDForeman* F, uint8 Choice);
	UFUNCTION(Server, Reliable) void ServerEndTalk(AKDForeman* F);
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

	UPROPERTY() TObjectPtr<UInputMappingContext> Mapping;
	UPROPERTY() TObjectPtr<UInputAction> MoveAction;
	UPROPERTY() TObjectPtr<UInputAction> LookAction;
	UPROPERTY() TArray<TObjectPtr<UInputAction>> Buttons;
	UPROPERTY() TObjectPtr<AKDInteractable> Focus;
	/** Birakilan koli rafa varana kadar eller onu izler. */
	UPROPERTY() TObjectPtr<AKDCrate> Following;

	bool bLoaded = false, bShoulder = false, bFocusOk = false, bViewReady = false;
	FString FocusText;
	float LastYaw = 0.f, TurnYaw = 0.f, FollowLeft = 0.f, TiredShown = 0.f;
	bool bTurning = false;
};
