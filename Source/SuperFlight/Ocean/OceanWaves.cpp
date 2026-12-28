#include "OceanWaves.h"

namespace
{
	enum class EWaveGroup : uint8
	{
		Swell,
		Chop,
		Sync,
		Ripple
	};

	struct FWaveShape
	{
		EWaveGroup Group;
		double Length;
		double Angle;
	};

	constexpr FWaveShape Shapes[FOceanWaves::Num] = {
		{ EWaveGroup::Swell, 193.0, 0.60 },
		{ EWaveGroup::Swell, 137.0, 1.15 },
		{ EWaveGroup::Swell, 101.0, 0.10 },
		{ EWaveGroup::Swell, 71.0, -2.10 },
		{ EWaveGroup::Swell, 53.0, 1.90 },
		{ EWaveGroup::Chop, 41.0, 0.35 },
		{ EWaveGroup::Chop, 31.0, -0.70 },
		{ EWaveGroup::Chop, 23.0, 2.45 },
		{ EWaveGroup::Chop, 18.1, 1.30 },
		{ EWaveGroup::Chop, 14.3, -1.75 },
		{ EWaveGroup::Sync, 120.0, 0.0 },
		{ EWaveGroup::Sync, 60.0, 0.0 },
		{ EWaveGroup::Ripple, 8.3, 2.05 },
		{ EWaveGroup::Ripple, 6.1, -0.55 },
		{ EWaveGroup::Ripple, 4.3, 3.70 },
		{ EWaveGroup::Ripple, 3.1, 0.75 },
		{ EWaveGroup::Ripple, 2.3, -1.45 },
		{ EWaveGroup::Ripple, 1.6, 2.75 }
	};

	constexpr double Gravity = 9.81;
	constexpr double MaxSharpness = 0.9;
}

FOceanWaves::FOceanWaves(const FOceanWaveSettings& Settings)
{
	const double GroupHeights[] = { Settings.SwellHeight, Settings.ChopHeight, Settings.SyncHeight, Settings.RippleHeight };
	double GroupLengths[UE_ARRAY_COUNT(GroupHeights)] = {};
	for (const FWaveShape& Shape : Shapes)
	{
		GroupLengths[int32(Shape.Group)] += Shape.Length;
	}

	double Steepness = 0.0;
	for (int32 Index = 0; Index < Num; ++Index)
	{
		const FWaveShape& Shape = Shapes[Index];
		FOceanWave& Wave = Waves[Index];
		Wave.Direction = FVector2D(FMath::Cos(Shape.Angle), FMath::Sin(Shape.Angle));
		Wave.Length = Shape.Length;
		Wave.WaveNumber = UE_DOUBLE_TWO_PI / Shape.Length;
		Wave.Speed = FMath::Sqrt(Gravity * Wave.WaveNumber) * Settings.Speed;
		Wave.Height = 0.5 * GroupHeights[int32(Shape.Group)] * Shape.Length / GroupLengths[int32(Shape.Group)];
		Steepness += Wave.Height * Wave.WaveNumber;
		MaxHeight += Wave.Height;
	}

	const double Push = FMath::Min(1.0, FMath::Clamp(Settings.Sharpness, 0.0, MaxSharpness) / FMath::Max(Steepness, UE_SMALL_NUMBER));
	for (FOceanWave& Wave : Waves)
	{
		Wave.Push = Wave.Height * Push;
	}
}

double FOceanWaves::GetPhase(int32 Index, const FVector2D& Position, double Time) const
{
	const FOceanWave& Wave = Waves[Index];
	return FMath::Fmod((Wave.Direction | Position) * Wave.WaveNumber - Wave.Speed * Time, UE_DOUBLE_TWO_PI);
}

double FOceanWaves::GetScale(double RockDistance) const
{
	return FMath::Clamp(RockDistance * 0.5 / FMath::Max(MaxHeight, 0.01), 0.0, 1.0);
}

double FOceanWaves::GetCellFade(double Length, double Cell)
{
	return FMath::Clamp(Length / (Cell * 4.0) - 1.0, 0.0, 1.0);
}

FVector FOceanWaves::GetOffset(const FVector2D& Position, double Time, double Scale) const
{
	FVector Offset = FVector::ZeroVector;
	for (int32 Index = 0; Index < Num; ++Index)
	{
		const FOceanWave& Wave = Waves[Index];
		const double Fade = GetCellFade(Wave.Length, FinestCell);
		double Sin;
		double Cos;
		FMath::SinCos(&Sin, &Cos, GetPhase(Index, Position, Time));
		Offset += FVector(Wave.Direction * (Wave.Push * Cos), Wave.Height * Sin) * Fade;
	}
	return Offset * Scale;
}

double FOceanWaves::GetHeight(const FVector2D& Position, double Time, TFunctionRef<double(const FVector2D&)> GetRockDistance) const
{
	FVector2D Source = Position;
	FVector Offset = FVector::ZeroVector;
	for (int32 Step = 0; Step < 6; ++Step)
	{
		Offset = GetOffset(Source, Time, GetScale(GetRockDistance(Source)));
		Source = Position - FVector2D(Offset);
	}
	return Offset.Z;
}
