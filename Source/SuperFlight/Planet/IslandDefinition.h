#pragma once

#include "CoreMinimal.h"
#include "IslandSynTex.h"

class FIslandShape;

struct FIslandSample
{
	FVector Position = FVector::ZeroVector;
	float SeabedHeight = 0.f;
};

struct FIslandDensity
{
	TConstArrayView<TSharedRef<const FIslandShape>> Shapes;

	float operator()(const FIslandSample& Sample) const;
};

class FIslandShape
{
public:
	virtual ~FIslandShape() = default;

	virtual float Apply(const FIslandSample& Sample, const FIslandDensity& Before) const = 0;
	virtual bool MayAddRock(const FBox& Box) const { return false; }
	virtual double GetTop() const { return 0.0; }
	virtual double GetSpread() const { return 0.0; }
};

inline float FIslandDensity::operator()(const FIslandSample& Sample) const
{
	return Shapes.IsEmpty() ? float(Sample.Position.Z) - Sample.SeabedHeight : Shapes.Last()->Apply(Sample, { Shapes.LeftChop(1) });
}

struct FIslandDefinition
{
	static constexpr double Reach = 1300.0;

	uint32 Seed = 0;
	double Radius = 0.0;
	double Height = 0.0;
	double Twist = 0.0;
	FLinearColor RockColor = FLinearColor::Gray;
	FLinearColor TopColor = FLinearColor::Green;
	TArray<TSharedRef<const FIslandShape>> Shapes;
	TArray<FIslandSynTex> SynTexLayers;
};
