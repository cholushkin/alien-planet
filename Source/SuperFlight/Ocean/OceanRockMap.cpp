#include "OceanRockMap.h"
#include "PlanetTerrain.h"
#include "Async/ParallelFor.h"

FOceanRockMap FOceanRockMap::Build(const FPlanetTerrain& Terrain, const FVector2D& Center)
{
	constexpr int32 SamplesPerCell = 2;
	constexpr int32 SampleCount = Resolution * SamplesPerCell + 1;
	constexpr double Step = Cell / SamplesPerCell;

	FOceanRockMap Map;
	Map.Center = Center;
	const FVector2D Corner = Center - Size * 0.5;

	TArray<float> Samples;
	Samples.SetNumUninitialized(SampleCount * SampleCount);
	ParallelFor(SampleCount, [&](int32 Y)
	{
		for (int32 X = 0; X < SampleCount; ++X)
		{
			Samples[Y * SampleCount + X] = Terrain.Sample(FVector(Corner + FVector2D(X, Y) * Step, 0.0));
		}
	}, EParallelForFlags::BackgroundPriority);

	Map.Distances.SetNumUninitialized(Resolution * Resolution);
	for (int32 Y = 0; Y < Resolution; ++Y)
	{
		for (int32 X = 0; X < Resolution; ++X)
		{
			float Nearest = TNumericLimits<float>::Max();
			for (int32 SampleY = FMath::Max((Y - 1) * SamplesPerCell, 0); SampleY <= FMath::Min((Y + 2) * SamplesPerCell, SampleCount - 1); ++SampleY)
			{
				for (int32 SampleX = FMath::Max((X - 1) * SamplesPerCell, 0); SampleX <= FMath::Min((X + 2) * SamplesPerCell, SampleCount - 1); ++SampleX)
				{
					Nearest = FMath::Min(Nearest, Samples[SampleY * SampleCount + SampleX]);
				}
			}
			Map.Distances[Y * Resolution + X] = FFloat16(FMath::Max(Nearest, 0.f));
		}
	}
	return Map;
}

double FOceanRockMap::Sample(const FVector2D& Position) const
{
	const FVector2D At = (Position - Center) / Cell + Resolution * 0.5 - 0.5;
	const FVector2D Floor(FMath::FloorToDouble(At.X), FMath::FloorToDouble(At.Y));
	const FVector2D Blend = At - Floor;
	auto Read = [&](int32 X, int32 Y)
	{
		X = FMath::Clamp(int32(Floor.X) + X, 0, Resolution - 1);
		Y = FMath::Clamp(int32(Floor.Y) + Y, 0, Resolution - 1);
		return double(Distances[Y * Resolution + X].GetFloat());
	};
	return FMath::Lerp(FMath::Lerp(Read(0, 0), Read(1, 0), Blend.X), FMath::Lerp(Read(0, 1), Read(1, 1), Blend.X), Blend.Y);
}
