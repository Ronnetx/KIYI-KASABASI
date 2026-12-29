#pragma once
#include "GameFramework/Actor.h"
#include "KDWeather.generated.h"

class UInstancedStaticMeshComponent;

/** Yalnizca yerelde yasar: kameranin cevresine yagmur damlasi koyar, zeminin islakligini malzemelere yazar.
 *  Agdan yalnizca siddet gelir, damlalar gonderilmez. Her damla ustundeki catiyi yoklar, icerisi kuru kalir. */
UCLASS()
class AKDWeather : public AActor
{
	GENERATED_BODY()
public:
	AKDWeather();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
protected:
	struct FDrop { FVector At; float Floor; float Splash; };
	void Respawn(FDrop& D, const FVector& Eye, bool bAnyHeight) const;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Rain;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Rings;
	UPROPERTY() TObjectPtr<class UMaterialParameterCollection> World;
	TArray<FDrop> Drops;
};
