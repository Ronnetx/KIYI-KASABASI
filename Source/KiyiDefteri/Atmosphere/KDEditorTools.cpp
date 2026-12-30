#include "Atmosphere/KDEditorTools.h"
#include "Stateless/NiagaraStatelessDistribution.h"
#include "UObject/UnrealType.h"
#include "Engine/World.h"
#if WITH_EDITOR
#include "Editor.h"
#endif

bool UKDEditorTools::SetProp(UObject* O, FName Prop, const FString& Text)
{
#if WITH_EDITOR
	FProperty* P = O ? O->GetClass()->FindPropertyByName(Prop) : nullptr;
	if (!P) { UE_LOG(LogTemp, Error, TEXT("ALAN yok: %s.%s"), *GetNameSafe(O), *Prop.ToString()); return false; }
	O->Modify();
	if (!P->ImportText_InContainer(*Text, O, O, PPF_None)) { UE_LOG(LogTemp, Error, TEXT("ALAN yazilamadi: %s = %s"), *Prop.ToString(), *Text); return false; }
	FPropertyChangedEvent E(P);
	O->PostEditChangeProperty(E);
	return true;
#else
	return false;
#endif
}

FString UKDEditorTools::GetProp(UObject* O, FName Prop)
{
	FString T;
#if WITH_EDITOR
	if (FProperty* P = O ? O->GetClass()->FindPropertyByName(Prop) : nullptr) { P->ExportText_InContainer(0, T, O, O, O, PPF_None); }
#endif
	return T;
}

bool UKDEditorTools::SetRange(UObject* O, FName Prop, FVector Min, FVector Max)
{
#if WITH_EDITOR
	FStructProperty* P = O ? FindFProperty<FStructProperty>(O->GetClass(), Prop) : nullptr;
	if (!P) { UE_LOG(LogTemp, Error, TEXT("ALAN yok: %s.%s"), *GetNameSafe(O), *Prop.ToString()); return false; }
	O->Modify();
	void* At = P->ContainerPtrToValuePtr<void>(O);
	const FVector3f A(Min), B(Max);
	if (P->Struct == FNiagaraDistributionRangeFloat::StaticStruct()) { static_cast<FNiagaraDistributionRangeFloat*>(At)->InitRange(A.X, B.X); }
	else if (P->Struct == FNiagaraDistributionRangeVector2::StaticStruct())
	{
		auto* D = static_cast<FNiagaraDistributionRangeVector2*>(At);
		D->Mode = ENiagaraDistributionMode::NonUniformRange; D->Min = FVector2f(A.X, A.Y); D->Max = FVector2f(B.X, B.Y);
		D->ChannelConstantsAndRanges = { A.X, A.Y, B.X, B.Y };
	}
	else if (P->Struct == FNiagaraDistributionRangeVector3::StaticStruct())
	{
		auto* D = static_cast<FNiagaraDistributionRangeVector3*>(At);
		D->Mode = ENiagaraDistributionMode::NonUniformRange; D->Min = A; D->Max = B;
		D->ChannelConstantsAndRanges = { A.X, A.Y, A.Z, B.X, B.Y, B.Z };
	}
	else { UE_LOG(LogTemp, Error, TEXT("ALAN dagilim degil: %s (%s)"), *Prop.ToString(), *P->Struct->GetName()); return false; }
	FPropertyChangedEvent E(P);
	O->PostEditChangeProperty(E);
	return true;
#else
	return false;
#endif
}

bool UKDEditorTools::SetSpawnRate(UObject* O, float Rate)
{
	const FString V = FString::SanitizeFloat(Rate);
	return SetProp(O, TEXT("SpawnInfos"), FString::Printf(TEXT("((SourceId=%s,Type=Rate,Rate=(Mode=UniformConstant,ChannelConstantsAndRanges=(%s),Min=%s,Max=%s)))"), *FGuid::NewGuid().ToString(), *V, *V, *V));
}

TArray<int32> UKDEditorTools::BakeHeights(FVector2D From, float Step, int32 NX, int32 NY)
{
	TArray<int32> Out;
#if WITH_EDITOR
	UWorld* W = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (!W) { return Out; }
	Out.Reserve(NX * NY);
	for (int32 y = 0; y < NY; ++y)
	{
		for (int32 x = 0; x < NX; ++x)
		{
			const FVector A(From.X + (x + 0.5) * Step, From.Y + (y + 0.5) * Step, 6000.0);
			FHitResult Hit;
			const bool bHit = W->LineTraceSingleByChannel(Hit, A, A - FVector(0, 0, 6500), ECC_Visibility);
			Out.Add(bHit ? FMath::Clamp(FMath::RoundToInt32(Hit.Location.Z * 10.0), -5000, 60000) : -1600);
		}
	}
#endif
	return Out;
}
