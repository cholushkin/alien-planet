#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "IslandModifiers.h"
#include "IslandSynTex.h"
#include "StructUtils/InstancedStruct.h"
#include "IslandPreset.generated.h"

class UMaterialInterface;
struct FIslandDefinition;

USTRUCT()
struct FIslandColors
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category="Colors")
	FLinearColor Rock = FLinearColor(0.1f, 0.06f, 0.14f);

	/** Flat ground above the beach */
	UPROPERTY(EditAnywhere, Category="Colors")
	FLinearColor Top = FLinearColor(0.02f, 0.28f, 0.2f);
};

/** Ranges are smallest and largest value. The island seed picks a value between them */
USTRUCT()
struct FIslandGeneration
{
	GENERATED_BODY()

	/** Another seed gives another island from the same values */
	UPROPERTY(EditAnywhere, Category="Generation", meta=(ClampMin="0"))
	int32 Seed = 1;

	/** Width of one voxel, which is also about the size of the flat triangles. Half the size needs several times longer */
	UPROPERTY(EditAnywhere, Category="Generation", meta=(ClampMin="1", ClampMax="32", Units="m"))
	float VoxelSize = 4.f;

	UPROPERTY(EditAnywhere, Category="Generation")
	TSoftObjectPtr<UMaterialInterface> Material = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Planet/M_Terrain.M_Terrain")));

	UPROPERTY(EditAnywhere, Category="Generation", meta=(ClampMin="100", ClampMax="1000", Units="m"))
	FFloatInterval Radius = FFloatInterval(700.f, 1000.f);

	/** Highest hills above water. Spires, arches and floating formations can be higher */
	UPROPERTY(EditAnywhere, Category="Generation", meta=(ClampMin="10", ClampMax="1000", Units="m"))
	FFloatInterval Height = FFloatInterval(150.f, 330.f);

	/** How far shapes are bent */
	UPROPERTY(EditAnywhere, Category="Generation", meta=(ClampMin="0", ClampMax="150", Units="m"))
	FFloatInterval Twist = FFloatInterval(30.f, 90.f);

	/** The island seed picks one entry */
	UPROPERTY(EditAnywhere, Category="Generation")
	TArray<FIslandColors> Colors;

	/** Each modifier works on the result of the one before */
	UPROPERTY(EditAnywhere, Category="Generation", meta=(ExcludeBaseStruct))
	TArray<TInstancedStruct<FIslandModifier>> Modifiers;

	/** Separate geometry that stands on the island, such as a city. Each entry is one place */
	UPROPERTY(EditAnywhere, Category="Generation", meta=(TitleProperty="Name"))
	TArray<FIslandSynTex> SynTexLayers;
};

/** Everything about one island. Duplicate the asset to make another island */
UCLASS()
class UIslandPreset : public UDataAsset
{
	GENERATED_BODY()

public:
	UIslandPreset();

	virtual void PreSave(FObjectPreSaveContext Context) override;

	TSharedRef<const FIslandDefinition> CreateIsland(uint32 Seed) const;

	/** After a change, run SuperFlight.Island.Generate */
	UPROPERTY(EditAnywhere, Category="Generation", meta=(ShowOnlyInnerProperties))
	FIslandGeneration Generation;
};
