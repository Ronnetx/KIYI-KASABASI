#pragma once
#include "CoreMinimal.h"

/** Content/Data/EskiRihtim.json icindeki guzergahlar. Metre, x dogu, y kuzey. */
struct FKDRoute
{
	FString Name, From, To;
	bool bLoaded = false;
	float PlanSeconds = 0.f;
	TArray<FVector2D> Path;

	static TArray<FKDRoute> Load();
	/** Harita metresinden dunya santimetresine. Kuzey, dunyada -Y. */
	static FVector2D ToWorld(const FVector2D& P) { return FVector2D(P.X * 100.0, -P.Y * 100.0); }
};
