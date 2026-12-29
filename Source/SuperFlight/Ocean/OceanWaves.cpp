#include "OceanWaves.h"

namespace
{
	struct FWaveShape
	{
		EOceanWaveGroup Group;
		double Length;
		double Angle;
	};

	constexpr FWaveShape Shapes[FOceanWaves::Num] = {
		{ EOceanWaveGroup::Swell, 193.0, 0.60 },
		{ EOceanWaveGroup::Swell, 137.0, 1.15 },
		{ EOceanWaveGroup::Swell, 101.0, 0.10 },
		{ EOceanWaveGroup::Swell, 71.0, -2.10 },
		{ EOceanWaveGroup::Swell, 53.0, 1.90 },
		{ EOceanWaveGroup::Chop, 41.0, 0.35 },
		{ EOceanWaveGroup::Chop, 31.0, -0.70 },
		{ EOceanWaveGroup::Chop, 23.0, 2.45 },
		{ EOceanWaveGroup::Chop, 18.1, 1.30 },
		{ EOceanWaveGroup::Chop, 14.3, -1.75 },
		{ EOceanWaveGroup::Sync, 120.0, 0.0 },
		{ EOceanWaveGroup::Sync, 60.0, 0.0 },
		{ EOceanWaveGroup::Ripple, 8.3, 2.05 },
		{ EOceanWaveGroup::Ripple, 6.1, -0.55 },
		{ EOceanWaveGroup::Ripple, 4.3, 3.70 },
		{ EOceanWaveGroup::Ripple, 3.1, 0.75 },
		{ EOceanWaveGroup::Ripple, 2.3, -1.45 },
		{ EOceanWaveGroup::Ripple, 1.6, 2.75 }
	};

	constexpr double EarthGravity = 9.81;
	constexpr double MaxSharpness = 0.9;

	double GetGroupLength(EOceanWaveGroup Group)
	{
		double Length = 0.0;
		for (const FWaveShape& Shape : Shapes)
		{
			Length += Shape.Group == Group ? Shape.Length : 0.0;
		}
		return Length;
	}
}

FOceanWaveSettings FOceanWaveMoods::Blend(const FOceanMood& Mood) const
{
	FOceanWaveSettings Settings;
	Settings.SwellHeight = FMath::Lerp(Calm.SwellHeight, Angry.SwellHeight, Mood.Agitation) * (1.0 - Mood.Sync);
	Settings.ChopHeight = FMath::Lerp(Calm.ChopHeight, Angry.ChopHeight, Mood.Agitation) * (1.0 - Mood.Sync);
	Settings.SyncHeight = SyncHeight * Mood.Sync;
	Settings.RippleHeight = FMath::Lerp(Calm.RippleHeight, Angry.RippleHeight, Mood.Agitation) * (1.0 - Mood.Sync);
	Settings.Sharpness = FMath::Lerp(Calm.Sharpness, Angry.Sharpness, Mood.Agitation);

	const double Height = Settings.SwellHeight + Settings.ChopHeight + Settings.SyncHeight + Settings.RippleHeight;
	const double Flat = FMath::Lerp(1.0, FMath::Min(1.0, WatchingHeight / FMath::Max(Height, 0.01)), Mood.Attention);
	Settings.SwellHeight *= Flat;
	Settings.ChopHeight *= Flat;
	Settings.SyncHeight *= Flat;
	Settings.RippleHeight *= Flat;
	Settings.Sharpness *= Flat;
	return Settings;
}

FOceanWaveShape::FOceanWaveShape(const FOceanWaveSettings& Settings)
	: Heights{ Settings.SwellHeight, Settings.ChopHeight, Settings.SyncHeight, Settings.RippleHeight }
{
	double Steepness = 0.0;
	for (int32 Group = 0; Group < int32(EOceanWaveGroup::Num); ++Group)
	{
		MaxHeight += 0.5 * Heights[Group];
		Steepness += Heights[Group] * FOceanWaves::GetGroupSteepness(EOceanWaveGroup(Group));
	}
	Push = FMath::Min(1.0, FMath::Clamp(Settings.Sharpness, 0.0, MaxSharpness) / FMath::Max(Steepness, UE_SMALL_NUMBER));
}

FOceanWaveShape& FOceanWaveShape::LimitToRock(double RockDistance)
{
	const double Scale = FMath::Clamp(RockDistance * 0.5 / FMath::Max(MaxHeight, 0.01), 0.0, 1.0);
	for (double& Height : Heights)
	{
		Height *= Scale;
	}
	MaxHeight *= Scale;
	return *this;
}

FOceanWaves::FOceanWaves(double Speed)
{
	for (int32 Index = 0; Index < Num; ++Index)
	{
		const FWaveShape& Shape = Shapes[Index];
		FOceanWave& Wave = Waves[Index];
		Wave.Group = Shape.Group;
		Wave.Direction = FVector2D(FMath::Cos(Shape.Angle), FMath::Sin(Shape.Angle));
		Wave.Length = Shape.Length;
		Wave.WaveNumber = UE_DOUBLE_TWO_PI / Shape.Length;
		Wave.Speed = FMath::Sqrt(EarthGravity * Wave.WaveNumber) * Speed;
		Wave.Share = 0.5 * Shape.Length / GetGroupLength(Shape.Group);
	}
}

double FOceanWaves::GetGroupSteepness(EOceanWaveGroup Group)
{
	static const TStaticArray<double, int32(EOceanWaveGroup::Num)> Steepness = []
	{
		TStaticArray<double, int32(EOceanWaveGroup::Num)> Result(InPlace, 0.0);
		for (const FWaveShape& Shape : Shapes)
		{
			Result[int32(Shape.Group)] += UE_DOUBLE_PI / GetGroupLength(Shape.Group);
		}
		return Result;
	}();
	return Steepness[int32(Group)];
}

double FOceanWaves::GetPhase(int32 Index, const FVector2D& Position, double Time) const
{
	const FOceanWave& Wave = Waves[Index];
	return FMath::Fmod((Wave.Direction | Position) * Wave.WaveNumber - Wave.Speed * Time, UE_DOUBLE_TWO_PI);
}

double FOceanWaves::GetCellFade(double Length, double Cell)
{
	return FMath::Clamp(Length / (Cell * 4.0) - 1.0, 0.0, 1.0);
}

FVector FOceanWaves::GetOffset(const FVector2D& Position, double Time, const FOceanWaveShape& Shape) const
{
	FVector Offset = FVector::ZeroVector;
	for (int32 Index = 0; Index < Num; ++Index)
	{
		const FOceanWave& Wave = Waves[Index];
		const double Height = Wave.Share * Shape.Heights[int32(Wave.Group)] * GetCellFade(Wave.Length, FinestCell);
		double Sin;
		double Cos;
		FMath::SinCos(&Sin, &Cos, GetPhase(Index, Position, Time));
		Offset += FVector(Wave.Direction * (Height * Shape.Push * Cos), Height * Sin);
	}
	return Offset;
}

double FOceanWaves::GetHeight(const FVector2D& Position, double Time, TFunctionRef<FOceanWaveShape(const FVector2D&)> GetShape) const
{
	FVector2D Source = Position;
	FVector Offset = FVector::ZeroVector;
	for (int32 Step = 0; Step < 6; ++Step)
	{
		Offset = GetOffset(Source, Time, GetShape(Source));
		Source = Position - FVector2D(Offset);
	}
	return Offset.Z;
}
