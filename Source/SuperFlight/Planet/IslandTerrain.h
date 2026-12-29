#pragma once

#include "CoreMinimal.h"
#include "IslandDefinition.h"

class FIslandTerrain
{
public:
	explicit FIslandTerrain(const TSharedRef<const FIslandDefinition>& InIsland);

	float Sample(const FVector& Position, float SeabedHeight) const;
	FLinearColor GetColor(const FVector& Position, const FVector3f& Normal) const;
	bool MayContainRock(const FBox& Box) const;
	double GetTop() const { return Top; }

	static float GetStrength(const FVector& Position);

private:
	TSharedRef<const FIslandDefinition> Island;
	FVector Spread = FVector::ZeroVector;
	double Top = 0.0;
};
