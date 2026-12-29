#pragma once

#include "CoreMinimal.h"

class FPlanetTerrain;

struct FOceanRockMap
{
	static constexpr int32 Resolution = 256;
	static constexpr double Cell = 16.0;
	static constexpr double Size = Resolution * Cell;

	FVector2D Center = FVector2D::ZeroVector;
	TArray<FFloat16> Distances;

	static FOceanRockMap Build(const FPlanetTerrain& Terrain, const FVector2D& Center);
	double Sample(const FVector2D& Position) const;
};
