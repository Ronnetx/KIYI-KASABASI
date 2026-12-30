#include "KDSave.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Crc.h"

namespace { constexpr int32 Head = 12; }

bool UKDSave::IsWhole(const TArray<uint8>& F)
{
	if (F.Num() < 64) { return false; }
	if (FMemory::Memcmp(F.GetData(), "GVAS", 4) == 0) { return true; }
	if (FMemory::Memcmp(F.GetData(), "KDS1", 4) != 0) { return false; }
	int32 Size = 0; uint32 Sum = 0;
	FMemory::Memcpy(&Size, F.GetData() + 4, 4); FMemory::Memcpy(&Sum, F.GetData() + 8, 4);
	return Size == F.Num() - Head && FCrc::MemCrc32(F.GetData() + Head, Size) == Sum;
}

UKDSave* UKDSave::Read(const FString& Slot)
{
	TArray<uint8> F;
	if (!UGameplayStatics::LoadDataFromSlot(F, Slot, 0) || !IsWhole(F)) { return nullptr; }
	if (F[0] == 'K') { F.RemoveAt(0, Head); }
	return Cast<UKDSave>(UGameplayStatics::LoadGameFromMemory(F));
}

bool UKDSave::Write(const FString& Slot)
{
	TArray<uint8> B;
	if (!UGameplayStatics::SaveGameToMemory(this, B)) { return false; }
	const int32 Size = B.Num();
	const uint32 Sum = FCrc::MemCrc32(B.GetData(), Size);
	TArray<uint8> F;
	F.SetNumUninitialized(Head + Size);
	FMemory::Memcpy(F.GetData(), "KDS1", 4); FMemory::Memcpy(F.GetData() + 4, &Size, 4); FMemory::Memcpy(F.GetData() + 8, &Sum, 4);
	FMemory::Memcpy(F.GetData() + Head, B.GetData(), Size);
	return UGameplayStatics::SaveDataToSlot(F, Slot, 0);
}
