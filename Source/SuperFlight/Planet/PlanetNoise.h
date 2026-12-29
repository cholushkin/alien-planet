#pragma once

#include "CoreMinimal.h"

namespace PlanetNoise
{
	uint32 Mix(uint32 Seed, uint32 Value);
	float Sample(const FVector& Position, double CellSize, uint32 Seed);
	float SmoothMin(float A, float B, float Blend);
	float SmoothMax(float A, float B, float Blend);
}
