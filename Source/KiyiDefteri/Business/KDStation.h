#pragma once
#include "KDProps.h"
#include "KDStation.generated.h"

/** Kurulmus ekipman: paketleme masasi ve tarti. Metal raf AKDShelf'tir.
 *  Is, basinda biri durdukca ilerler. Birakilirsa kaldigi yerden surer. */
UCLASS()
class AKDStation : public AKDInteractable
{
	GENERATED_BODY()
public:
	AKDStation();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual FString Prompt(const AKDCharacter& Who, bool& bOk) const override;
	virtual void Use(AKDCharacter& Who) override;
	virtual FVector FocusPoint() const override { return GetActorLocation() + FVector(0, 0, 95); }

	FVector Front() const { return GetActorTransform().TransformPosition(FVector(80, 0, 0)); }
	AKDCrate* GetOutput() const;
	bool IsFree() const;
	void Begin(ACharacter& Who, FName InProduct);
	void Leave(const ACharacter* Who);

	UPROPERTY(Replicated) FName Equip;
	UPROPERTY(Replicated) int32 Serial = 0;
	UPROPERTY(Replicated) FName Product;
	/** 0-1 */
	UPROPERTY(Replicated) float Progress = 0.f;
	UPROPERTY(Replicated) TObjectPtr<ACharacter> Worker;
	/** Isin basindakinin kalitesi, ilerlemeyle agirlikli. */
	float Quality = 0.f;
protected:
	void Finish();
	UPROPERTY(Replicated) TObjectPtr<AKDCrate> Output;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UTextRenderComponent> Sign;
};
