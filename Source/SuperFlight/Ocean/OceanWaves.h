#pragma once

#include "CoreMinimal.h"

struct FOceanWave
{
	FVector2D Direction;
	double Length;
	double WaveNumber;
	double Speed;
	double Height;
	double Push;
};

struct FOceanWaveSettings
{
	double SwellHeight = 1.0;
	double ChopHeight = 0.25;
	double SyncHeight = 0.0;
	double RippleHeight = 0.07;
	double Sharpness = 0.6;
	double Speed = 0.7;
};

class FOceanWaves
{
public:
	static constexpr int32 Num = 18;
	static constexpr double FinestCell = 2.0;

	explicit FOceanWaves(const FOceanWaveSettings& Settings = FOceanWaveSettings());

	const FOceanWave& operator[](int32 Index) const { return Waves[Index]; }
	double GetMaxHeight() const { return MaxHeight; }
	double GetPhase(int32 Index, const FVector2D& Position, double Time) const;
	double GetScale(double RockDistance) const;
	FVector GetOffset(const FVector2D& Position, double Time, double Scale) const;
	double GetHeight(const FVector2D& Position, double Time, TFunctionRef<double(const FVector2D&)> GetRockDistance) const;

	static double GetCellFade(double Length, double Cell);

private:
	FOceanWave Waves[Num];
	double MaxHeight = 0.0;
};
