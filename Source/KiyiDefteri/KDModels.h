#pragma once
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

/** Tools/model_uret.py ve Tools/harita_kur.py ciktilari. Blender'dan gelen dosya ayni adla uzerine alinir. */
inline UStaticMesh* KDModel(const TCHAR* Name)
{
	return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Models/%s.%s"), Name, Name));
}
inline UMaterialInterface* KDMaterial(const TCHAR* Name)
{
	return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/%s.%s"), Name, Name));
}
