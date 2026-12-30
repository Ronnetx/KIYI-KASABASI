#pragma once
#include "GameFramework/PlayerController.h"
#include "KDPlayerController.generated.h"

/** Oturumla ilgili istekler. Oyun ici islerin istekleri AKDCharacter icindedir. */
UCLASS()
class AKDPlayerController : public APlayerController
{
	GENERATED_BODY()
public:
	/** Beden silinmeden once yerini ve elindekini kurtarir (motor Logout'u bedenden sonra cagirir). */
	virtual void PawnLeavingGame() override;

	UFUNCTION(Server, Reliable) void ServerReady(bool bReady);
	/** Yalnizca ev sahibi. */
	UFUNCTION(Server, Reliable) void ServerStartGame();
	UFUNCTION(Server, Reliable) void ServerSkipNight(bool bOn);
	UFUNCTION(Client, Reliable) void ClientHostLeft();

	bool IsHost() const { return HasAuthority() && IsLocalController(); }
	/** Konuk: ev sahibinden kac saniyedir ses yok. Ev sahibinde ve tek kisilik oyunda 0. */
	float SilentFor() const;
};
