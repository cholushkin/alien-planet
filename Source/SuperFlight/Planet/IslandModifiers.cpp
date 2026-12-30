#include "IslandModifiers.h"
#include "IslandDefinition.h"
#include "PlanetNoise.h"
#include "Math/RandomStream.h"

using PlanetNoise::Mix;

namespace
{
	constexpr float ShapeBlend = 30.f;
	constexpr float ShapeRoughness = 9.f;
	constexpr double ShapeMargin = 45.0;

	double Pick(const FRandomStream& Random, const FFloatInterval& Range)
	{
		return Random.FRandRange(Range.Min, Range.Max);
	}

	int32 Pick(const FRandomStream& Random, const FInt32Interval& Range)
	{
		return FMath::Max(Random.RandRange(Range.Min, Range.Max), 0);
	}

	FVector PickPoint(const FRandomStream& Random, double MaxDistance)
	{
		const double Angle = Random.FRandRange(0.0, UE_DOUBLE_TWO_PI);
		const double Distance = MaxDistance * FMath::Sqrt(Random.FRand());
		return FVector(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, 0.0);
	}

	FVector Flat(const FVector& Position)
	{
		return FVector(Position.X, Position.Y, 0.5);
	}

	class FBaseShape : public FIslandShape
	{
	public:
		uint32 Seed = 0;
		double Radius = 0.0;
		float Height = 0.f;
		float Outline = 0.f;
		double HillSize = 0.0;
		float TerraceHeight = 0.f;
		float Roughness = 0.f;

		virtual float Apply(const FIslandSample& Sample, const FIslandDensity& Before) const override
		{
			const float Distance = Before(Sample);
			const FVector& Position = Sample.Position;
			const FVector OnMap = Flat(Position);
			const float CoastNoise = PlanetNoise::Sample(OnMap, 512.0, Mix(Seed, 1)) + 0.33f * PlanetNoise::Sample(OnMap, 128.0, Mix(Seed, 2));
			const double Shore = FMath::Clamp(Radius * (1.0 + Outline * CoastNoise), Radius * 0.4, FIslandDefinition::Reach);
			const float Edge = float(1.0 - Position.Size2D() / Shore);
			if (Edge <= 0.f)
			{
				return Distance;
			}

			const float Land = FMath::SmoothStep(0.f, 0.45f, Edge);
			const float Ridge = 1.f - FMath::Abs(PlanetNoise::Sample(OnMap, HillSize * 2.0, Mix(Seed, 3)));
			const float Hills = FMath::Clamp(0.5f + 0.5f * PlanetNoise::Sample(OnMap, HillSize, Mix(Seed, 4)), 0.f, 1.f);
			float Peak = Height * (0.15f + 0.6f * Ridge * Ridge * Hills + 0.25f * Land);
			if (TerraceHeight > 1.f)
			{
				const float Level = Peak / TerraceHeight;
				const float Step = FMath::FloorToFloat(Level);
				Peak = TerraceHeight * (Step + FMath::SmoothStep(0.65f, 1.f, Level - Step));
			}

			const float Bumps = PlanetNoise::Sample(Position, 128.0, Mix(Seed, 5)) + 0.45f * PlanetNoise::Sample(Position, 64.0, Mix(Seed, 6)) + 0.15f * PlanetNoise::Sample(Position, 32.0, Mix(Seed, 7));
			const float LandDistance = (float(Position.Z) - FMath::Lerp(Sample.SeabedHeight, Peak, Land)) * FMath::Lerp(1.f, 0.6f, Land) - Land * Roughness * Bumps;
			return FMath::Min(Distance, LandDistance);
		}

		virtual double GetTop() const override
		{
			return Height + TerraceHeight + Roughness * 1.7 / 0.6;
		}

		virtual bool MayAddRock(const FBox& Box) const override
		{
			const FVector2D Nearest = FVector2D(Box.GetClosestPointTo(FVector::ZeroVector));
			return Box.Min.Z <= GetTop() && Nearest.Size() <= FIslandDefinition::Reach;
		}
	};

	class FNoiseLandShape : public FIslandShape
	{
	public:
		uint32 Seed = 0;
		double Radius = 0.0;
		float Height = 0.f;
		double FeatureSize = 0.0;
		int32 Octaves = 1;
		float Persistence = 0.f;
		float Softness = 0.f;
		float Threshold = 0.f;

		virtual float Apply(const FIslandSample& Sample, const FIslandDensity& Before) const override
		{
			constexpr float Contrast = 1.4f;
			constexpr float Steepness = 0.6f;
			const float Distance = Before(Sample);
			const float FromCenter = float(Sample.Position.Size2D() / Radius);
			if (FromCenter >= 1.f)
			{
				return Distance;
			}

			const FVector OnMap = Flat(Sample.Position);
			float Sum = 0.f;
			float Total = 0.f;
			float Strength = 1.f;
			double Size = FeatureSize;
			for (int32 Octave = 0; Octave < Octaves; ++Octave)
			{
				Sum += Strength * PlanetNoise::Sample(OnMap, Size, Mix(Seed, Octave + 1));
				Total += Strength;
				Strength *= Persistence;
				Size *= 0.5;
			}
			const float Noise = FMath::Clamp(0.5f + 0.5f * Contrast * Sum / Total, 0.f, 1.f);
			const float Level = Noise * (1.f - FMath::SmoothStep(1.f - Softness, 1.f, FromCenter)) - Threshold;
			const float Surface = Level > 0.f
				? Height * Level / (1.f - Threshold)
				: Sample.SeabedHeight * FMath::SmoothStep(0.f, 1.f, -Level / Threshold);
			return FMath::Min(Distance, (float(Sample.Position.Z) - Surface) * Steepness);
		}

		virtual double GetTop() const override { return Height; }

		virtual bool MayAddRock(const FBox& Box) const override
		{
			return Box.Min.Z <= Height && FVector2D(Box.GetClosestPointTo(FVector(0.0, 0.0, Box.Min.Z))).Size() <= Radius;
		}
	};

	class FOverhangShape : public FIslandShape
	{
	public:
		uint32 Seed = 0;
		float Depth = 0.f;
		double Spacing = 0.0;

		virtual float Apply(const FIslandSample& Sample, const FIslandDensity& Before) const override
		{
			const float Distance = Before(Sample);
			const float Nearness = 1.f - FMath::SmoothStep(Depth, Depth * 1.5f + 1.f, FMath::Abs(Distance));
			if (Nearness <= 0.f || Sample.Position.Z <= 5.0)
			{
				return Distance;
			}

			const double Level = Sample.Position.Z / Spacing + 0.35 * PlanetNoise::Sample(Flat(Sample.Position), 256.0, Mix(Seed, 1));
			const float Phase = float(Level - FMath::FloorToDouble(Level));
			const float Push = Depth * Nearness * FMath::SmoothStep(0.f, 0.6f, Phase) * (1.f - FMath::SmoothStep(0.6f, 1.f, Phase)) * FMath::SmoothStep(5.f, 30.f, float(Sample.Position.Z));
			if (Push < 0.01f)
			{
				return Distance;
			}

			constexpr double Step = 4.0;
			auto DistanceAt = [&](const FVector& Offset) { return Before({ Sample.Position + Offset, Sample.SeabedHeight }); };
			const FVector2D Slope(
				(DistanceAt(FVector(Step, 0.0, 0.0)) - Distance) / Step,
				(DistanceAt(FVector(0.0, Step, 0.0)) - Distance) / Step);
			const FVector2D ToRock = -Slope / FMath::Max(Slope.Size(), 0.4);
			return FMath::Min(Distance, DistanceAt(FVector(ToRock * Push, 0.0)));
		}

		virtual double GetSpread() const override { return Depth; }
	};

	class FCaveShape : public FIslandShape
	{
	public:
		uint32 Seed = 0;
		double IslandRadius = 0.0;
		float TunnelRadius = 0.f;
		double Spacing = 0.0;
		float ChamberLimit = 1.f;

		virtual float Apply(const FIslandSample& Sample, const FIslandDensity& Before) const override
		{
			constexpr float Blend = 8.f;
			const float Distance = Before(Sample);
			const float Scale = float(Spacing) / 1.3f;
			const float LargestCut = FMath::Max(TunnelRadius, (1.1f - ChamberLimit) * Scale);
			if (Distance > LargestCut + Blend)
			{
				return Distance;
			}

			const FVector& Position = Sample.Position;
			const FVector Stretched(Position.X, Position.Y, Position.Z * 1.6);
			const float A = PlanetNoise::Sample(Stretched, Spacing, Mix(Seed, 1));
			const float B = PlanetNoise::Sample(Stretched, Spacing, Mix(Seed, 2));
			const float Tunnel = FMath::Sqrt(A * A + B * B) * Scale - TunnelRadius;
			const float Chamber = (ChamberLimit - PlanetNoise::Sample(Stretched, Spacing * 1.5, Mix(Seed, 3))) * Scale;
			const float Outside = FMath::SmoothStep(0.85f, 1.1f, float(Position.Size2D() / IslandRadius)) + FMath::SmoothStep(130.f, 175.f, float(-Position.Z));
			const float Cave = (TunnelRadius > 0.1f ? FMath::Min(Tunnel, Chamber) : Chamber) + Outside * (LargestCut + Blend);
			return PlanetNoise::SmoothMax(Distance, -Cave, Blend);
		}
	};

	class FArchShape : public FIslandShape
	{
	public:
		struct FArch
		{
			FVector Center;
			FVector Axis;
			double Radius;
			double Thickness;

			double Reach() const { return Radius + Thickness + ShapeMargin; }
		};

		uint32 Seed = 0;
		TArray<FArch> Arches;

		virtual float Apply(const FIslandSample& Sample, const FIslandDensity& Before) const override
		{
			float Distance = Before(Sample);
			const float Bumps = ShapeRoughness * PlanetNoise::Sample(Sample.Position, 32.0, Mix(Seed, 1));
			for (const FArch& Arch : Arches)
			{
				const FVector Offset = Sample.Position - Arch.Center;
				if (Offset.SizeSquared() < FMath::Square(Arch.Reach()))
				{
					const double AlongAxis = Offset | Arch.Axis;
					const double InPlane = (Offset - Arch.Axis * AlongAxis).Size() - Arch.Radius;
					Distance = PlanetNoise::SmoothMin(Distance, float(FVector2D(AlongAxis, InPlane).Size() - Arch.Thickness) + Bumps, ShapeBlend);
				}
			}
			return Distance;
		}

		virtual bool MayAddRock(const FBox& Box) const override
		{
			return Arches.ContainsByPredicate([&](const FArch& Arch) { return Box.ComputeSquaredDistanceToPoint(Arch.Center) <= FMath::Square(Arch.Reach()); });
		}

		virtual double GetTop() const override
		{
			double Top = 0.0;
			for (const FArch& Arch : Arches)
			{
				Top = FMath::Max(Top, Arch.Center.Z + Arch.Reach());
			}
			return Top;
		}
	};

	class FSpireShape : public FIslandShape
	{
	public:
		struct FSpire
		{
			FVector Base;
			FVector Tip;
			double Radius;
			FBox Box;
		};

		uint32 Seed = 0;
		TArray<FSpire> Spires;

		virtual float Apply(const FIslandSample& Sample, const FIslandDensity& Before) const override
		{
			float Distance = Before(Sample);
			const float Bumps = ShapeRoughness * 0.6f * PlanetNoise::Sample(Sample.Position, 32.0, Mix(Seed, 1));
			for (const FSpire& Spire : Spires)
			{
				if (Spire.Box.IsInsideOrOn(Sample.Position))
				{
					const FVector Direction = Spire.Tip - Spire.Base;
					const double Along = FMath::Clamp(((Sample.Position - Spire.Base) | Direction) / Direction.SizeSquared(), 0.0, 1.0);
					const double Radius = FMath::Lerp(Spire.Radius, FMath::Min(Spire.Radius, 7.0), FMath::Pow(Along, 0.7));
					Distance = PlanetNoise::SmoothMin(Distance, float((Sample.Position - Spire.Base - Direction * Along).Size() - Radius) * 0.9f + Bumps, ShapeBlend);
				}
			}
			return Distance;
		}

		virtual bool MayAddRock(const FBox& Box) const override
		{
			return Spires.ContainsByPredicate([&](const FSpire& Spire) { return Spire.Box.Intersect(Box); });
		}

		virtual double GetTop() const override
		{
			double Top = 0.0;
			for (const FSpire& Spire : Spires)
			{
				Top = FMath::Max(Top, Spire.Box.Max.Z);
			}
			return Top;
		}
	};

	class FFloatingShape : public FIslandShape
	{
	public:
		struct FRock
		{
			FVector Center;
			FVector Radii;

			double Reach() const { return Radii.GetMax() + ShapeMargin; }
		};

		uint32 Seed = 0;
		TArray<FRock> Rocks;

		virtual float Apply(const FIslandSample& Sample, const FIslandDensity& Before) const override
		{
			float Distance = Before(Sample);
			const float Bumps = ShapeRoughness * PlanetNoise::Sample(Sample.Position, 32.0, Mix(Seed, 1));
			for (const FRock& Rock : Rocks)
			{
				const FVector Offset = Sample.Position - Rock.Center;
				if (Offset.SizeSquared() < FMath::Square(Rock.Reach()))
				{
					Distance = PlanetNoise::SmoothMin(Distance, float(((Offset / Rock.Radii).Size() - 1.0) * Rock.Radii.GetMin()) + Bumps, 10.f);
				}
			}
			return Distance;
		}

		virtual bool MayAddRock(const FBox& Box) const override
		{
			return Rocks.ContainsByPredicate([&](const FRock& Rock) { return Box.ComputeSquaredDistanceToPoint(Rock.Center) <= FMath::Square(Rock.Reach()); });
		}

		virtual double GetTop() const override
		{
			double Top = 0.0;
			for (const FRock& Rock : Rocks)
			{
				Top = FMath::Max(Top, Rock.Center.Z + Rock.Reach());
			}
			return Top;
		}
	};
}

TSharedPtr<const FIslandShape> FIslandBase::Create(const FIslandDefinition& Island, uint32 Seed) const
{
	const FRandomStream Random{int32(Seed)};
	TSharedRef<FBaseShape> Shape = MakeShared<FBaseShape>();
	Shape->Seed = Seed;
	Shape->Radius = Island.Radius;
	Shape->Height = float(Island.Height);
	Shape->Outline = float(Pick(Random, Outline));
	Shape->HillSize = FMath::Max(Pick(Random, HillSize), 50.0);
	Shape->TerraceHeight = float(Pick(Random, TerraceHeight));
	Shape->Roughness = float(Pick(Random, Roughness));
	return Shape;
}

TSharedPtr<const FIslandShape> FIslandNoiseLand::Create(const FIslandDefinition& Island, uint32 Seed) const
{
	const FRandomStream Random{int32(Seed)};
	TSharedRef<FNoiseLandShape> Shape = MakeShared<FNoiseLandShape>();
	Shape->Seed = Seed;
	Shape->Radius = Island.Radius;
	Shape->Height = float(Island.Height);
	Shape->FeatureSize = FMath::Max(Pick(Random, FeatureSize), 50.0);
	Shape->Octaves = FMath::Clamp(Octaves, 1, 6);
	Shape->Persistence = float(Pick(Random, Persistence));
	Shape->Softness = FMath::Clamp(float(Pick(Random, Softness)), 0.05f, 1.f);
	Shape->Threshold = FMath::Clamp(float(Pick(Random, Threshold)), 0.02f, 0.9f);
	return Shape;
}

TSharedPtr<const FIslandShape> FIslandOverhangs::Create(const FIslandDefinition& Island, uint32 Seed) const
{
	const FRandomStream Random{int32(Seed)};
	TSharedRef<FOverhangShape> Shape = MakeShared<FOverhangShape>();
	Shape->Seed = Seed;
	Shape->Depth = float(Pick(Random, Depth));
	Shape->Spacing = FMath::Max(Pick(Random, Spacing), 20.0);
	return Shape;
}

TSharedPtr<const FIslandShape> FIslandCaves::Create(const FIslandDefinition& Island, uint32 Seed) const
{
	const FRandomStream Random{int32(Seed)};
	TSharedRef<FCaveShape> Shape = MakeShared<FCaveShape>();
	Shape->Seed = Seed;
	Shape->IslandRadius = Island.Radius;
	Shape->TunnelRadius = float(Pick(Random, TunnelRadius));
	Shape->Spacing = FMath::Max(Pick(Random, Spacing), 40.0);
	Shape->ChamberLimit = FMath::Lerp(1.1f, 0.3f, float(Pick(Random, Chambers)));
	return Shape;
}

TSharedPtr<const FIslandShape> FIslandArches::Create(const FIslandDefinition& Island, uint32 Seed) const
{
	const FRandomStream Random{int32(Seed)};
	TSharedRef<FArchShape> Shape = MakeShared<FArchShape>();
	Shape->Seed = Seed;
	for (int32 Left = Pick(Random, Count); Left > 0; --Left)
	{
		FArchShape::FArch& Arch = Shape->Arches.AddDefaulted_GetRef();
		Arch.Center = PickPoint(Random, Island.Radius * 0.65) + FVector(0.0, 0.0, Random.FRandRange(0.0, Island.Height * 0.7));
		const FVector Direction = PickPoint(Random, 1.0).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
		Arch.Axis = (Direction + FVector(0.0, 0.0, Random.FRandRange(-0.4, 0.4))).GetSafeNormal();
		Arch.Radius = Pick(Random, Radius);
		Arch.Thickness = Pick(Random, Thickness);
	}
	return Shape;
}

TSharedPtr<const FIslandShape> FIslandSpires::Create(const FIslandDefinition& Island, uint32 Seed) const
{
	const FRandomStream Random{int32(Seed)};
	TSharedRef<FSpireShape> Shape = MakeShared<FSpireShape>();
	Shape->Seed = Seed;
	for (int32 Left = Pick(Random, Count); Left > 0; --Left)
	{
		FSpireShape::FSpire& Spire = Shape->Spires.AddDefaulted_GetRef();
		Spire.Base = PickPoint(Random, Island.Radius * 0.75) - FVector(0.0, 0.0, 60.0);
		const FVector Direction = PickPoint(Random, 1.0).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
		Spire.Tip = Spire.Base + Direction * Pick(Random, Lean);
		Spire.Tip.Z = FMath::Max(Pick(Random, Height), 10.0);
		Spire.Radius = Pick(Random, Radius);
		Spire.Box = FBox(TArray<FVector>{ Spire.Base, Spire.Tip }).ExpandBy(Spire.Radius + ShapeMargin);
	}
	return Shape;
}

TSharedPtr<const FIslandShape> FIslandFloatingRocks::Create(const FIslandDefinition& Island, uint32 Seed) const
{
	const FRandomStream Random{int32(Seed)};
	TSharedRef<FFloatingShape> Shape = MakeShared<FFloatingShape>();
	Shape->Seed = Seed;
	for (int32 Left = Pick(Random, Count); Left > 0; --Left)
	{
		FFloatingShape::FRock& Rock = Shape->Rocks.AddDefaulted_GetRef();
		Rock.Center = PickPoint(Random, Island.Radius * 0.8) + FVector(0.0, 0.0, Pick(Random, Altitude));
		const double Size = FMath::Max(Pick(Random, Radius), 10.0);
		Rock.Radii.X = Size * Random.FRandRange(0.8, 1.3);
		Rock.Radii.Y = Size * Random.FRandRange(0.8, 1.3);
		Rock.Radii.Z = Size * Random.FRandRange(0.4, 0.9);
	}
	return Shape;
}
