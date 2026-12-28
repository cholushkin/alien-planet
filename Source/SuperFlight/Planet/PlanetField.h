#pragma once

#include "CoreMinimal.h"

enum class EPlanetIslandStyle : uint8
{
	Arches,
	Spires,
	Sponge,
	Terraces,
	Floating,
	Count
};

struct FPlanetArch
{
	FVector Center;
	FVector Axis;
	double Radius;
	double Thickness;
};

struct FPlanetSpire
{
	FVector Base;
	FVector Tip;
	double BaseRadius;
};

struct FPlanetFloatingRock
{
	FVector Center;
	FVector Radii;
};

struct FPlanetIsland
{
	EPlanetIslandStyle Style;
	uint32 Seed;
	double Radius;
	double Height;
	double Warp;
	FLinearColor RockColor;
	FLinearColor TopColor;
	TArray<FPlanetArch> Arches;
	TArray<FPlanetSpire> Spires;
	TArray<FPlanetFloatingRock> FloatingRocks;
};

struct FPlanetHex
{
	int32 Column = 0;
	int32 Row = 0;
	FVector2D FromCenter = FVector2D::ZeroVector;
};

class FPlanetField
{
public:
	static constexpr double GridUnit = 1024.0;
	static constexpr double ColumnSpacing = 3072.0;
	static constexpr double MinZ = -200.0;
	static constexpr double MaxZ = 720.0;

	FPlanetField(int32 InSeed, int32 InColumns, int32 InRows);

	float Sample(const FVector& Position) const;
	FLinearColor GetColor(const FVector& Position, const FVector3f& Normal) const;
	bool MayContainSurface(const FBox& Box) const;

	FVector2D Wrap(const FVector2D& Position) const;
	FPlanetHex FindHex(const FVector2D& Position) const;
	FVector2D GetHexCenter(int32 Column, int32 Row) const;
	const FPlanetIsland& GetIsland(int32 Column, int32 Row) const { return Islands[Row * Columns + Column]; }

	int32 GetColumns() const { return Columns; }
	int32 GetRows() const { return Rows; }
	FVector2D GetSize() const { return Size; }

private:
	float Noise(const FVector& Position, double CellSize, uint32 Salt) const;
	float Seabed(const FVector& Position) const;
	void CreateIsland(FPlanetIsland& Island, uint32 IslandSeed) const;

	int32 Seed;
	int32 Columns;
	int32 Rows;
	double RowSpacing;
	FVector2D Size;
	TArray<FPlanetIsland> Islands;
};
