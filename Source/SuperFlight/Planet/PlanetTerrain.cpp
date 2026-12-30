#include "PlanetTerrain.h"
#include "PlanetNoise.h"

using PlanetNoise::Mix;

namespace
{
	constexpr float LowestSeabed = -185.f;
	constexpr float HighestSeabed = -45.f;
	constexpr double SolidBottom = FPlanetTerrain::Bottom + 5.0;
}

FPlanetTerrain::FPlanetTerrain(uint32 InWorldSeed, const TSharedPtr<const FIslandDefinition>& InIsland)
	: WorldSeed(InWorldSeed)
{
	if (InIsland)
	{
		Island.Emplace(InIsland.ToSharedRef());
	}
}

float FPlanetTerrain::GetSeabedHeight(const FVector& Position) const
{
	const FVector OnMap(Position.X, Position.Y, 100.0);
	const float Height = -115.f
		+ 55.f * PlanetNoise::Sample(OnMap, 1024.0, Mix(WorldSeed, 1))
		+ 14.f * PlanetNoise::Sample(OnMap, 256.0, Mix(WorldSeed, 2))
		+ 3.f * PlanetNoise::Sample(OnMap, 64.0, Mix(WorldSeed, 3));
	return FMath::Clamp(Height, LowestSeabed, HighestSeabed);
}

float FPlanetTerrain::Sample(const FVector& Position) const
{
	const float SeabedHeight = GetSeabedHeight(Position);
	const float Distance = Island ? Island->Sample(Position, SeabedHeight) : float(Position.Z) - SeabedHeight;
	return FMath::Min(Distance, float(Position.Z - SolidBottom));
}

FLinearColor FPlanetTerrain::GetColor(const FVector& Position, const FVector3f& Normal) const
{
	const float Variation = 0.5f + 0.5f * PlanetNoise::Sample(Position, 64.0, Mix(WorldSeed, 4));
	FLinearColor Color = FLinearColor(0.16f, 0.13f, 0.17f) * (0.7f + 0.6f * Variation);
	if (Island)
	{
		const float AboveWater = FMath::SmoothStep(-30.f, 4.f, float(Position.Z));
		Color = FMath::Lerp(Color, Island->GetColor(Position, Normal), FIslandTerrain::GetStrength(Position) * FMath::Lerp(0.5f, 1.f, AboveWater));
	}
	Color.A = 1.f;
	return Color;
}

bool FPlanetTerrain::MayContainSurface(const FBox& Box) const
{
	if (Box.Max.Z < SolidBottom)
	{
		return false;
	}
	return Box.Min.Z <= HighestSeabed || (Island && Island->MayContainRock(Box));
}

FBox FPlanetTerrain::GetBounds() const
{
	const FVector2D Reach(FIslandDefinition::Reach);
	return FBox(FVector(-Reach, Bottom), FVector(Reach, FMath::Max(Island ? Island->GetTop() : 0.0, 0.0)));
}

double FPlanetTerrain::FindGround(const FVector2D& Position) const
{
	constexpr double Step = 2.0;
	double Air = GetBounds().Max.Z + Step;
	while (Air - Step > Bottom && Sample(FVector(Position, Air - Step)) > 0.f)
	{
		Air -= Step;
	}
	double Rock = Air - Step;
	for (int32 Index = 0; Index < 8; ++Index)
	{
		const double Middle = (Air + Rock) * 0.5;
		(Sample(FVector(Position, Middle)) > 0.f ? Air : Rock) = Middle;
	}
	return Rock;
}
