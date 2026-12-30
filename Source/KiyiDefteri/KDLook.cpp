#include "KDLook.h"
#include "KDAnim.h"
#include "KDGameState.h"
#include "KDModels.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	FLinearColor Hex(const TCHAR* H) { return FLinearColor(FColor::FromHex(H)); }
	const TCHAR* PlayerHex[] = { TEXT("C9982F"), TEXT("A65A3C"), TEXT("D9CDB4"), TEXT("4E3A56"), TEXT("6B6A5C"), TEXT("6E7A86"), TEXT("8A3F3A"), TEXT("3F4A3A"), TEXT("1E6F6A") };
	const TCHAR* SkinHex[] = { TEXT("E8C3A4"), TEXT("D6A67F"), TEXT("BD8660"), TEXT("966344"), TEXT("6E4630"), TEXT("4A3024") };
	const TCHAR* EyeHex[] = { TEXT("4A3222"), TEXT("6B7A4A"), TEXT("5C7F95"), TEXT("2A211C") };
	const TCHAR* HairHex[] = { TEXT("2B211C"), TEXT("5A3A24"), TEXT("9A7142"), TEXT("16161A"), TEXT("9C9A94") };
	const TCHAR* PantsHex[] = { TEXT("3E4A58"), TEXT("3A3833"), TEXT("5B5038") };
	const TCHAR* Hats[] = { TEXT("SM_Kasket"), TEXT("SM_Bere"), TEXT("SM_Kapuson"), TEXT("SM_Kulaklikli") };
	const TCHAR* Bags[] = { TEXT("SM_PostaCantasi"), TEXT("SM_SirtCantasi"), TEXT("SM_Cuval"), TEXT("SM_AletCantasi") };
	const FName BagBones[] = { TEXT("spine_03"), TEXT("spine_04"), TEXT("spine_04"), TEXT("pelvis") };
}

const TArray<FKDLook::FField>& FKDLook::Fields()
{
	static const TArray<FField> F = {
		{ TEXT("Beden"), { TEXT("A, 178 cm"), TEXT("B, 168 cm") }, &FKDLook::Body },
		{ TEXT("Ten"), { TEXT("1"), TEXT("2"), TEXT("3"), TEXT("4"), TEXT("5"), TEXT("6") }, &FKDLook::Skin },
		{ TEXT("Göz"), { TEXT("Kahve"), TEXT("Ela"), TEXT("Gri mavi"), TEXT("Siyah") }, &FKDLook::Eyes },
		{ TEXT("Saç"), { TEXT("Kazınmış"), TEXT("Kısa"), TEXT("Yanları uzun"), TEXT("Uzun"), TEXT("Topuz") }, &FKDLook::Hair },
		{ TEXT("Saç rengi"), { TEXT("Koyu kahve"), TEXT("Kahve"), TEXT("Kumral"), TEXT("Siyah"), TEXT("Kır") }, &FKDLook::HairColor },
		{ TEXT("Sakal"), { TEXT("Yok"), TEXT("Bıyık"), TEXT("Kirli sakal"), TEXT("Tam sakal") }, &FKDLook::Beard },
		{ TEXT("Üst"), { TEXT("Kısa işçi montu"), TEXT("Uzun palto") }, &FKDLook::Top },
		{ TEXT("Alt"), { TEXT("Kot"), TEXT("Kumaş pantolon"), TEXT("İş pantolonu") }, &FKDLook::Pants },
		{ TEXT("Ayakkabı"), { TEXT("Bağcıklı bot"), TEXT("Lastik çizme") }, &FKDLook::Shoes },
		{ TEXT("Atkı"), { TEXT("Yok"), TEXT("Var") }, &FKDLook::Scarf },
	};
	return F;
}

void FKDLook::Clamp()
{
	Slot = FMath::Min<uint8>(Slot, 8);
	for (const FField& F : Fields()) { this->*F.Value = FMath::Min<uint8>(this->*F.Value, uint8(F.Options.Num() - 1)); }
}

FKDLook FKDLook::Starter(int32 Slot)
{
	// Deniz, Halil, Meryem (05, bolum 4) ve dorduncu oyuncu.
	FKDLook L[4];
	L[1].Skin = 3; L[1].Hair = 0; L[1].HairColor = 4; L[1].Beard = 3; L[1].Top = 1; L[1].Pants = 1; L[1].Eyes = 3;
	L[2].Body = 1; L[2].Skin = 2; L[2].Hair = 4; L[2].HairColor = 3; L[2].Pants = 2; L[2].Shoes = 1; L[2].Eyes = 1;
	L[3].Body = 1; L[3].Skin = 4; L[3].Hair = 3; L[3].HairColor = 3; L[3].Top = 1; L[3].Eyes = 3;
	FKDLook R = L[FMath::Clamp(Slot, 0, 3)];
	R.Slot = uint8(FMath::Clamp(Slot, 0, 3));
	return R;
}

FLinearColor UKDLookComponent::PlayerColor(int32 Slot) { return Hex(PlayerHex[FMath::Clamp(Slot, 0, 8)]); }

UKDLookComponent::UKDLookComponent() { PrimaryComponentTick.bCanEverTick = true; }

void UKDLookComponent::Setup(USkeletalMeshComponent* InMesh)
{
	Mesh = InMesh;
	Mesh->SetAnimInstanceClass(UKDAnimInstance::StaticClass());
	// Uzaktaki govdeler daha seyrek canlandirilir, gorunmeyenler hic.
	Mesh->bEnableUpdateRateOptimizations = true;
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
}

void UKDLookComponent::Apply(const FKDLook& InLook, EKDOutfit InOutfit)
{
	if (bBuilt && Look == InLook && Outfit == InOutfit) { return; }
	Look = InLook;
	Look.Clamp();
	Outfit = InOutfit;
	bBuilt = true;
	Rebuild();
}

void UKDLookComponent::SetFirstPerson(bool bNew)
{
	bFirstPerson = bNew;
	if (!Mesh) { return; }
	// Kendi basimiz kameranin icinde kalir: bas ve sapka gizlenir, eller ve govde gorunur.
	if (bNew) { Mesh->HideBoneByName(TEXT("neck_01"), PBO_None); } else { Mesh->UnHideBoneByName(TEXT("neck_01")); }
	Mesh->SetCastShadow(!bNew);
	for (UStaticMeshComponent* P : Parts) { P->SetOwnerNoSee(bNew); P->SetCastShadow(!bNew); }
}

void UKDLookComponent::AddPart(const TCHAR* Model, FName Bone, const FLinearColor& Color)
{
	UStaticMesh* Asset = KDModel(Model);
	if (!Asset) { return; }
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(GetOwner());
	C->SetStaticMesh(Asset);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetupAttachment(Mesh, Bone);
	// Parcalar mankenin durus uzayinda modellendi: kemigin durus donusumunun tersi yerine oturtur.
	const FReferenceSkeleton& Ref = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	FTransform T = FTransform::Identity;
	for (int32 B = Ref.FindBoneIndex(Bone); B != INDEX_NONE; B = Ref.GetParentIndex(B)) { T = T * Ref.GetRefBonePose()[B]; }
	C->SetRelativeTransform(T.Inverse());
	C->RegisterComponent();
	if (UMaterialInstanceDynamic* M = C->CreateDynamicMaterialInstance(0, KDMaterial(TEXT("M_Parca"))))
	{
		M->SetVectorParameterValue(TEXT("Renk"), Color);
		Materials.Add(M);
	}
	Parts.Add(C);
}

void UKDLookComponent::Rebuild()
{
	if (!Mesh || GetNetMode() == NM_DedicatedServer) { return; }
	for (UStaticMeshComponent* P : Parts) { P->DestroyComponent(); }
	Parts.Reset();
	Skirt = nullptr;
	Materials.Reset();

	const TCHAR* Path = Look.Body ? TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple") : TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple");
	USkeletalMesh* Asset = LoadObject<USkeletalMesh>(nullptr, Path);
	if (!Asset) { return; }
	if (Mesh->GetSkeletalMeshAsset() != Asset) { Mesh->SetSkeletalMeshAsset(Asset); }
	Mesh->SetRelativeScale3D(FVector(Look.Body ? 0.945f : 1.f));

	const bool bGuard = Outfit == EKDOutfit::Devriye;
	const FLinearColor Own = bGuard ? Hex(TEXT("2B2E33")) : PlayerColor(Look.Slot);
	const FLinearColor Hair = Hex(HairHex[Look.HairColor]);
	const bool bOver = Outfit == EKDOutfit::Tulum;
	for (int32 i = 0; i < Mesh->GetNumMaterials(); ++i)
	{
		UMaterialInstanceDynamic* M = Mesh->CreateDynamicMaterialInstance(i, KDMaterial(TEXT("M_Karakter")));
		if (!M) { continue; }
		M->SetVectorParameterValue(TEXT("Ten"), Hex(SkinHex[Look.Skin]));
		M->SetVectorParameterValue(TEXT("Goz"), Hex(EyeHex[Look.Eyes]));
		M->SetVectorParameterValue(TEXT("Sac"), Hair);
		M->SetVectorParameterValue(TEXT("Ust"), bOver ? Hex(TEXT("5E5A3C")) : Own);
		M->SetVectorParameterValue(TEXT("Alt"), bOver ? Hex(TEXT("5E5A3C")) : Hex(PantsHex[Look.Pants]));
		M->SetVectorParameterValue(TEXT("Ayak"), Hex(Look.Shoes ? TEXT("2E3A30") : TEXT("4A3426")));
		M->SetVectorParameterValue(TEXT("Is"), Outfit == EKDOutfit::Onluk ? Hex(TEXT("CFC6B0")) : Hex(TEXT("77766E")));
		M->SetScalarParameterValue(TEXT("SacBicimi"), Look.Hair);
		M->SetScalarParameterValue(TEXT("SakalBicimi"), Look.Beard);
		M->SetScalarParameterValue(TEXT("UstBoyu"), 88.f);
		M->SetScalarParameterValue(TEXT("AyakBoyu"), Look.Shoes ? 34.f : 15.f);
		M->SetScalarParameterValue(TEXT("Kiyafet"), Outfit == EKDOutfit::DepoYelegi ? 1.f : Outfit == EKDOutfit::Onluk ? 2.f : 0.f);
		Materials.Add(M);
	}
	if (Look.Slot < 4)
	{
		AddPart(Hats[Look.Slot], TEXT("head"), Own);
		AddPart(Bags[Look.Slot], BagBones[Look.Slot], Own * 0.55f);
	}
	if (bGuard) { AddPart(TEXT("SM_Kasket"), TEXT("head"), Own); }
	if (!bOver) { AddPart(Look.Top ? TEXT("SM_PaltoEtek") : TEXT("SM_MontEtek"), TEXT("pelvis"), Own); Skirt = Parts.Num() ? Parts.Last() : nullptr; }
	if (Look.Scarf) { AddPart(TEXT("SM_Atki"), TEXT("neck_01"), Own * 0.8f); }
	if (Look.Hair == 4 && Look.Slot != 2) // Kapusonun altinda topuz gorunmez.
	 { AddPart(TEXT("SM_Topuz"), TEXT("head"), Hair); }
	SetFirstPerson(bFirstPerson);
}

void UKDLookComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Fn)
{
	Super::TickComponent(DeltaTime, TickType, Fn);
	if (!Mesh) { return; }
	if (Skirt) { Skirt->SetHiddenInGame(Anim.Sit > 0.f); }
	const AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	const float Rain = GS ? GS->GetRain() : 0.f;

	// Islanma: ustu acikken yagmurda artar, catida kurur. Yalnizca goruntudur, agdan gitmez.
	RoofCheck -= DeltaTime;
	if (RoofCheck <= 0.f)
	{
		RoofCheck = 0.5f;
		FHitResult Hit;
		FCollisionQueryParams Q;
		Q.AddIgnoredActor(GetOwner());
		const FVector From = GetOwner()->GetActorLocation() + FVector(0, 0, 100);
		bExposed = !GetWorld()->LineTraceSingleByChannel(Hit, From, From + FVector(0, 0, 6000), ECC_Visibility, Q);
	}
	const bool bRained = bExposed && !bCovered && Rain > 0.05f;
	Wet = FMath::Clamp(Wet + DeltaTime * (bRained ? Rain / 25.f : -1.f / 60.f), 0.f, 1.f);

	// Kisa jestler: yorgunken esneme, yagmurda alni siper etme.
	auto Gesture = [DeltaTime](float& Clock, float& Out, bool bWanted, float Every, float Length)
	{
		if (!bWanted && Out <= 0.f) { Clock = Every * 0.4f; return; }
		Clock -= DeltaTime;
		if (Clock < -Length) { Clock = FMath::FRandRange(Every * 0.7f, Every * 1.4f); }
		Out = Clock < 0.f ? FMath::Sin(FMath::Clamp(-Clock / Length, 0.f, 1.f) * PI) : 0.f;
	};
	const bool bFree = !Anim.bHands && !Anim.bLying && Anim.Talk <= 0.f && Anim.Work <= 0.f && Anim.Eat + Anim.Phone + Anim.Umbrella <= 0.f;
	Gesture(YawnAt, Anim.Yawn, bFree && Anim.Tired > 0.45f && Anim.Speed < 10.f, 11.f, 2.4f);
	Gesture(ShieldAt, Anim.Shield, bFree && bRained && Anim.Yawn <= 0.f, 9.f, 2.2f);

	// Goz kirpma ve konusurken agiz.
	Blink -= DeltaTime * (1.f + Anim.Tired);
	if (Blink < -0.15f) { Blink = FMath::FRandRange(2.f, 5.f); }
	const float T = GetWorld()->GetTimeSeconds();
	const float Lid = Anim.bLying ? 1.f : FMath::Max(Blink < 0.f ? 1.f : Anim.Tired * 0.45f, Anim.Yawn);
	const float Mouth = FMath::Max(Anim.Yawn, Anim.Talk * FMath::Abs(FMath::Sin(T * 9.f) * FMath::Sin(T * 3.7f)));
	for (UMaterialInstanceDynamic* M : Materials)
	{
		M->SetScalarParameterValue(TEXT("Islak"), Wet);
		M->SetScalarParameterValue(TEXT("Kapak"), Lid);
		M->SetScalarParameterValue(TEXT("Agiz"), Mouth);
	}
}
