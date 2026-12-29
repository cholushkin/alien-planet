#include "IslandTerrain.h"
#include "PlanetNoise.h"

using PlanetNoise::Mix;

namespace
{
	constexpr double TwistSize = 256.0;
	constexpr double UpwardTwist = 0.6;
}

FIslandTerrain::FIslandTerrain(const TSharedRef<const FIslandDefinition>& InIsland)
	: Island(InIsland)
{
	Spread = FVector(1.0, 1.0, UpwardTwist) * Island->Twist * 1.1;
	for (const TSharedRef<const FIslandShape>& Shape : Island->Shapes)
	{
		Spread += FVector(Shape->GetSpread(), Shape->GetSpread(), 0.0);
		Top = FMath::Max(Top, Shape->GetTop());
	}
	Top += Spread.Z;
}

float FIslandTerrain::GetStrength(const FVector& Position)
{
	return 1.f - FMath::SmoothStep(float(FIslandDefinition::Reach) - 150.f, float(FIslandDefinition::Reach), float(Position.Size2D()));
}

float FIslandTerrain::Sample(const FVector& Position, float SeabedHeight) const
{
	const float SeabedDistance = float(Position.Z) - SeabedHeight;
	const float Strength = GetStrength(Position);
	if (Strength <= 0.f)
	{
		return SeabedDistance;
	}

	FIslandSample Sample{ Position, SeabedHeight };
	if (Island->Twist > 0.0)
	{
		Sample.Position += Island->Twist * Strength * FVector(
			PlanetNoise::Sample(Position, TwistSize, Mix(Island->Seed, 101)),
			PlanetNoise::Sample(Position, TwistSize, Mix(Island->Seed, 102)),
			PlanetNoise::Sample(Position, TwistSize, Mix(Island->Seed, 103)) * UpwardTwist);
	}
	return FMath::Lerp(SeabedDistance, FIslandDensity{ Island->Shapes }(Sample), Strength);
}

FLinearColor FIslandTerrain::GetColor(const FVector& Position, const FVector3f& Normal) const
{
	const float Height = float(Position.Z);
	const float Variation = 0.5f + 0.5f * PlanetNoise::Sample(Position, 64.0, Mix(Island->Seed, 104));
	const float Layers = 0.5f + 0.5f * FMath::Sin(Height * 0.22f + 4.f * PlanetNoise::Sample(Position, 128.0, Mix(Island->Seed, 105)));
	const FLinearColor Rock = Island->RockColor * (0.6f + 0.5f * Layers) * (0.8f + 0.4f * Variation);
	const float Flatness = FMath::SmoothStep(0.55f, 0.8f, Normal.Z + 0.25f * (Variation - 0.5f)) * FMath::SmoothStep(2.f, 14.f, Height);
	return FMath::Lerp(Rock, Island->TopColor * (0.7f + 0.5f * Variation), Flatness);
}

bool FIslandTerrain::MayContainRock(const FBox& Box) const
{
	const FBox Reached = Box.ExpandBy(Spread);
	return Island->Shapes.ContainsByPredicate([&](const TSharedRef<const FIslandShape>& Shape) { return Shape->MayAddRock(Reached); });
}
