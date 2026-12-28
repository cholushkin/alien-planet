#pragma once

#include "CoreMinimal.h"
#include "OceanWaves.h"

struct FOceanSphere
{
	static constexpr int32 MaxActive = 16;

	FVector Center = FVector::ZeroVector;
	double Radius = 300.0;
	FOceanMood Mood;

	double GetEdge() const;
	double GetWeight(const FVector2D& Position) const;

	static FOceanMood GetMoodAt(TConstArrayView<FOceanSphere> Spheres, const FVector2D& Position);
};
