#include "PlanetNoise.h"

namespace
{
	uint32 HashNoiseCell(int32 X, int32 Y, int32 Z, uint32 Seed)
	{
		uint32 Hash = Seed * 0x9E3779B1u;
		Hash = (Hash ^ uint32(X)) * 0x85EBCA6Bu;
		Hash = (Hash ^ (Hash >> 13) ^ uint32(Y)) * 0xC2B2AE35u;
		Hash = (Hash ^ (Hash >> 16) ^ uint32(Z)) * 0x27D4EB2Fu;
		Hash = (Hash ^ (Hash >> 15)) * 0x85EBCA6Bu;
		return Hash ^ (Hash >> 13);
	}

	float NoiseGradient(uint32 Hash, float X, float Y, float Z)
	{
		const uint32 Index = Hash & 15;
		const float U = Index < 8 ? X : Y;
		const float V = Index < 4 ? Y : (Index == 12 || Index == 14 ? X : Z);
		return ((Index & 1) ? -U : U) + ((Index & 2) ? -V : V);
	}

	float NoiseFade(float T)
	{
		return T * T * T * (T * (T * 6.f - 15.f) + 10.f);
	}
}

uint32 PlanetNoise::Mix(uint32 Seed, uint32 Value)
{
	return HashNoiseCell(int32(Value), int32(Value >> 16), 0, Seed + 1);
}

float PlanetNoise::Sample(const FVector& Position, double CellSize, uint32 Seed)
{
	const FVector Cell = Position / CellSize;
	const int32 X0 = FMath::FloorToInt32(Cell.X);
	const int32 Y0 = FMath::FloorToInt32(Cell.Y);
	const int32 Z0 = FMath::FloorToInt32(Cell.Z);
	const float X = float(Cell.X - X0);
	const float Y = float(Cell.Y - Y0);
	const float Z = float(Cell.Z - Z0);
	const float U = NoiseFade(X);
	const float V = NoiseFade(Y);

	auto Layer = [&](int32 Step)
	{
		auto Corner = [&](int32 StepX, int32 StepY)
		{
			return NoiseGradient(HashNoiseCell(X0 + StepX, Y0 + StepY, Z0 + Step, Seed), X - StepX, Y - StepY, Z - Step);
		};
		return FMath::Lerp(FMath::Lerp(Corner(0, 0), Corner(1, 0), U), FMath::Lerp(Corner(0, 1), Corner(1, 1), U), V);
	};
	return FMath::Lerp(Layer(0), Layer(1), NoiseFade(Z));
}

float PlanetNoise::SmoothMin(float A, float B, float Blend)
{
	const float H = FMath::Max(Blend - FMath::Abs(A - B), 0.f) / Blend;
	return FMath::Min(A, B) - H * H * Blend * 0.25f;
}

float PlanetNoise::SmoothMax(float A, float B, float Blend)
{
	return -SmoothMin(-A, -B, Blend);
}
