#pragma once
#include "CoreMinimal.h"

class AKDCharacter;
class AKDPlayerState;
struct FKDLine;

/** Diyalog ve karar dili. JSON'daki kosullar ("guven>=55", "!vardiyada", "bugun:gec_geldi") ve eylemler ("vardiya", "siparis:x")
 *  burada karsiligini bulur. Kosullar yalnizca NPC'nin bilebilecegi seyleri gorur: uyku ve enerji bilerek yoktur. */
namespace KDTalk
{
	FString KeyOf(const FString& Condition);
	bool IsKnownKey(const FString& Key);
	bool IsKnownAction(const FString& Action);
	bool Check(const TArray<FString>& If, TFunctionRef<float(const FString&)> Value);

	/** Yalnizca agdan gelen veriyi okur, istemcide de calisir. */
	float Value(const AKDPlayerState& PS, FName Npc, const FString& Key);
	bool Check(const TArray<FString>& If, const AKDPlayerState& PS, FName Npc);
	FString Pick(const TArray<FKDLine>& Lines, const AKDPlayerState& PS, FName Npc);
	/** {ad}, {isletme}, {ucret:siparis} ve {herhangi_kosul_adi} yerine degerini yazar. */
	FString Fill(const FString& Text, const AKDPlayerState& PS, FName Npc);

	/** Sunucu. Eylem yapilamazsa false doner ve Why nedeni soyler. */
	bool Do(const FString& Action, AKDCharacter* Who, AKDPlayerState& PS, FName Npc, FString& Why);
}
