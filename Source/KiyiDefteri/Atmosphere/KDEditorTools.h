#pragma once
#include "Kismet/BlueprintFunctionLibrary.h"
#include "KDEditorTools.generated.h"

/** Tools/efekt_kur.py icin: Python'un goremedigi Niagara alanlarini adiyla yazar. Yalnizca editorde calisir. */
UCLASS()
class UKDEditorTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	/** Unreal metin bicimiyle bir alan yazar, or. "(X=1,Y=2,Z=3)". */
	UFUNCTION(BlueprintCallable, Category = "Kiyi") static bool SetProp(UObject* Object, FName Prop, const FString& Text);
	/** Niagara dagilimi: en az ve en cok. Kullanilmayan bilesenler yok sayilir. */
	UFUNCTION(BlueprintCallable, Category = "Kiyi") static bool SetRange(UObject* Object, FName Prop, FVector Min, FVector Max);
	UFUNCTION(BlueprintCallable, Category = "Kiyi") static bool SetSpawnRate(UObject* Emitter, float Rate);
	/** Editordeki haritada yukaridan asagi isin atar, yuzey yuksekligini milimetre doner (en alt -5000). Olculer cm. */
	UFUNCTION(BlueprintCallable, Category = "Kiyi") static TArray<int32> BakeHeights(FVector2D From, float Step, int32 NX, int32 NY);
	/** Dizi alanina metin yazar ve deger doner: bos ise alan yok. */
	UFUNCTION(BlueprintCallable, Category = "Kiyi") static FString GetProp(UObject* Object, FName Prop);
};
