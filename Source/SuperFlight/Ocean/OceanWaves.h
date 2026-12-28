#pragma once

#include "CoreMinimal.h"

struct FOceanMood
{
	double Attention = 0.0;
	double Agitation = 0.0;
	double Sync = 0.0;
};

enum class EOceanWaveGroup : uint8
{
	Swell,
	Chop,
	Sync,
	Ripple,
	Num
};

struct FOceanWave
{
	EOceanWaveGroup Group;
	FVector2D Direction;
	double Length;
	double WaveNumber;
	double Speed;
	double Share;
};

struct FOceanWaveSettings
{
	double SwellHeight = 1.0;
	double ChopHeight = 0.25;
	double SyncHeight = 0.0;
	double RippleHeight = 0.07;
	double Sharpness = 0.6;
};

struct FOceanWaveMoods
{
	FOceanWaveSettings Calm;
	FOceanWaveSettings Angry = { 4.5, 1.5, 0.0, 0.15, 0.9 };
	double SyncHeight = 3.0;
	double WatchingHeight = 0.3;

	FOceanWaveSettings Blend(const FOceanMood& Mood) const;
};

struct FOceanWaveShape
{
	explicit FOceanWaveShape(const FOceanWaveSettings& Settings);
	FOceanWaveShape& LimitToRock(double RockDistance);

	double Heights[int32(EOceanWaveGroup::Num)];
	double MaxHeight = 0.0;
	double Push = 0.0;
};

class FOceanWaves
{
public:
	static constexpr int32 Num = 18;
	static constexpr double FinestCell = 2.0;

	explicit FOceanWaves(double Speed = 0.7);

	const FOceanWave& operator[](int32 Index) const { return Waves[Index]; }
	double GetPhase(int32 Index, const FVector2D& Position, double Time) const;
	FVector GetOffset(const FVector2D& Position, double Time, const FOceanWaveShape& Shape) const;
	double GetHeight(const FVector2D& Position, double Time, TFunctionRef<FOceanWaveShape(const FVector2D&)> GetShape) const;

	static double GetCellFade(double Length, double Cell);
	static double GetGroupSteepness(EOceanWaveGroup Group);

private:
	FOceanWave Waves[Num];
};
