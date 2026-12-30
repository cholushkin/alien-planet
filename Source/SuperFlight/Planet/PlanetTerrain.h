#pragma once

#include "CoreMinimal.h"
#include "IslandTerrain.h"

class FPlanetTerrain
{
public:
	static constexpr double Bottom = -200.0;

	FPlanetTerrain(uint32 InWorldSeed, const TSharedPtr<const FIslandDefinition>& Island);

	float Sample(const FVector& Position) const;
	FLinearColor GetColor(const FVector& Position, const FVector3f& Normal) const;
	bool MayContainSurface(const FBox& Box) const;
	FBox GetBounds() const;
	double FindGround(const FVector2D& Position) const;

private:
	float GetSeabedHeight(const FVector& Position) const;

	uint32 WorldSeed;
	TOptional<FIslandTerrain> Island;
};
