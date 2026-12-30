#include "Online/KDPlayerController.h"
#include "KDGameMode.h"
#include "KDGameState.h"
#include "KDPlayerState.h"
#include "Online/KDSession.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"

void AKDPlayerController::PawnLeavingGame()
{
	if (AKDGameMode* GM = GetWorld()->GetAuthGameMode<AKDGameMode>()) { GM->ParkPawn(*this); }
	Super::PawnLeavingGame();
}

void AKDPlayerController::ServerReady_Implementation(bool bReady)
{
	AKDPlayerState* PS = GetPlayerState<AKDPlayerState>();
	AKDGameMode* GM = GetWorld()->GetAuthGameMode<AKDGameMode>();
	if (!PS || !GM) { return; }
	PS->bReady = bReady;
	PS->ForceNetUpdate();
	GM->CheckReady();
}

void AKDPlayerController::ServerStartGame_Implementation() { AKDGameMode* GM = GetWorld()->GetAuthGameMode<AKDGameMode>(); if (GM && IsHost()) { GM->StartFromLobby(); } }

void AKDPlayerController::ServerSkipNight_Implementation(bool bOn)
{
	AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	if (GS && IsHost()) { GS->bSkipNight = bOn; GS->ForceNetUpdate(); }
}

void AKDPlayerController::ClientHostLeft_Implementation()
{
	if (UKDSession* S = UKDSession::Get(this)) { S->GoToMenu(TEXT("Ev sahibi oyunu kapattı. İlerlemen onun kaydında duruyor.")); }
}

float AKDPlayerController::SilentFor() const
{
	const UNetDriver* D = GetNetMode() == NM_Client ? GetWorld()->GetNetDriver() : nullptr;
	return D && D->ServerConnection ? float(FPlatformTime::Seconds() - D->ServerConnection->LastReceiveRealtime) : 0.f;
}
