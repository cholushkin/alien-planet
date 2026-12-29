#pragma once

#include "CoreMinimal.h"
#include "IslandPreset.h"
#include "Materials/MaterialInterface.h"
#include "PlanetSettings.generated.h"

UCLASS(Config=Planet, DefaultConfig)
class UPlanetSettings : public UObject
{
	GENERATED_BODY()

public:
	static const UPlanetSettings& Reload();

	UPROPERTY(Config)
	bool bStartOnPlay = true;

	UPROPERTY(Config)
	FSoftObjectPath StartFromMap = FSoftObjectPath(TEXT("/Game/ThirdPerson/Lvl_ThirdPerson.Lvl_ThirdPerson"));

	UPROPERTY(Config)
	TSoftObjectPtr<UIslandPreset> IslandPreset = TSoftObjectPtr<UIslandPreset>(FSoftObjectPath(TEXT("/Game/Planet/IP_Default.IP_Default")));

	UPROPERTY(Config)
	int32 IslandSeed = 1;

	UPROPERTY(Config)
	TSoftObjectPtr<UMaterialInterface> TerrainMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Planet/M_Terrain.M_Terrain")));

	UPROPERTY(Config)
	float VoxelSize = 4.f;

	UPROPERTY(Config)
	float ApplyTimePerFrame = 2.f;
};
