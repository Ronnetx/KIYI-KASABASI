#include "KDRoutes.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

TArray<FKDRoute> FKDRoute::Load()
{
	TArray<FKDRoute> Out;
	FString Text;
	TSharedPtr<FJsonObject> Root;
	if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Data/EskiRihtim.json")))
		|| !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root)
	{
		UE_LOG(LogTemp, Error, TEXT("EskiRihtim.json okunamadi"));
		return Out;
	}
	for (const TSharedPtr<FJsonValue>& V : Root->GetArrayField(TEXT("routes")))
	{
		const TSharedPtr<FJsonObject> O = V->AsObject();
		FKDRoute& R = Out.AddDefaulted_GetRef();
		R.Name = O->GetStringField(TEXT("name"));
		R.From = O->GetStringField(TEXT("from"));
		R.To = O->GetStringField(TEXT("to"));
		R.bLoaded = O->GetBoolField(TEXT("loaded"));
		R.PlanSeconds = O->GetNumberField(TEXT("seconds"));
		for (const TSharedPtr<FJsonValue>& P : O->GetArrayField(TEXT("path")))
		{
			const TArray<TSharedPtr<FJsonValue>>& XY = P->AsArray();
			R.Path.Add(FVector2D(XY[0]->AsNumber(), XY[1]->AsNumber()));
		}
	}
	return Out;
}
