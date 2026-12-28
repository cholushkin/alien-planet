#pragma once

#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"
#include "UObject/Object.h"
#include "UObject/SoftObjectPath.h"
#include "PlanetSettings.generated.h"

UCLASS(Config=Planet, DefaultConfig)
class UPlanetSettings : public UObject
{
	GENERATED_BODY()

public:
	static const UPlanetSettings& Reload();
	void ApplyDebugDefaults() const;

	UPROPERTY(Config)
	bool bStartOnPlay = true;

	UPROPERTY(Config)
	FSoftObjectPath StartFromMap = FSoftObjectPath(TEXT("/Game/ThirdPerson/Lvl_ThirdPerson.Lvl_ThirdPerson"));

	UPROPERTY(Config)
	bool bRandomStartIsland = false;

	UPROPERTY(Config)
	int32 StartColumn = 1;

	UPROPERTY(Config)
	int32 StartRow = 1;

	UPROPERTY(Config)
	bool bInfo = true;

	UPROPERTY(Config)
	bool bMap = true;

	UPROPERTY(Config)
	bool bChunks = false;

	UPROPERTY(Config)
	bool bChunkLabels = false;

	UPROPERTY(Config)
	int32 ChunkLevel = -1;

	UPROPERTY(Config)
	float ChunkDistance = 1000.f;

	UPROPERTY(Config)
	bool bCollision = false;

	UPROPERTY(Config)
	bool bHexagons = false;

	UPROPERTY(Config)
	bool bPlanetEdges = false;
};

namespace PlanetDebug
{
	extern TAutoConsoleVariable<bool> Info;
	extern TAutoConsoleVariable<bool> Map;
	extern TAutoConsoleVariable<bool> Chunks;
	extern TAutoConsoleVariable<bool> ChunkLabels;
	extern TAutoConsoleVariable<int32> ChunkLevel;
	extern TAutoConsoleVariable<float> ChunkDistance;
	extern TAutoConsoleVariable<bool> Collision;
	extern TAutoConsoleVariable<bool> Hexagons;
	extern TAutoConsoleVariable<bool> PlanetEdges;
	extern TAutoConsoleVariable<bool> Ocean;
	extern TAutoConsoleVariable<bool> FreezeStreaming;
}
