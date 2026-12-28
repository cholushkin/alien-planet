#include "PlanetField.h"
#include "Math/RandomStream.h"

namespace
{
	constexpr double IslandReach = 1.3;

	uint32 HashCell(int32 X, int32 Y, int32 Z, uint32 Salt)
	{
		uint32 Hash = Salt * 0x9E3779B1u;
		Hash = (Hash ^ uint32(X)) * 0x85EBCA6Bu;
		Hash = (Hash ^ (Hash >> 13) ^ uint32(Y)) * 0xC2B2AE35u;
		Hash = (Hash ^ (Hash >> 16) ^ uint32(Z)) * 0x27D4EB2Fu;
		Hash = (Hash ^ (Hash >> 15)) * 0x85EBCA6Bu;
		return Hash ^ (Hash >> 13);
	}

	float Gradient(uint32 Hash, float X, float Y, float Z)
	{
		const uint32 Index = Hash & 15;
		const float U = Index < 8 ? X : Y;
		const float V = Index < 4 ? Y : (Index == 12 || Index == 14 ? X : Z);
		return ((Index & 1) ? -U : U) + ((Index & 2) ? -V : V);
	}

	float Fade(float T)
	{
		return T * T * T * (T * (T * 6.f - 15.f) + 10.f);
	}

	int32 WrapIndex(int64 Index, int32 Count)
	{
		const int64 Result = Index % Count;
		return int32(Result < 0 ? Result + Count : Result);
	}

	double WrapValue(double Value, double Period)
	{
		const double Result = Value - FMath::FloorToDouble(Value / Period) * Period;
		return Result >= Period ? 0.0 : Result;
	}

	float SmoothMin(float A, float B, float Blend)
	{
		const float H = FMath::Max(Blend - FMath::Abs(A - B), 0.f) / Blend;
		return FMath::Min(A, B) - H * H * Blend * 0.25f;
	}

	float SmoothMax(float A, float B, float Blend)
	{
		return -SmoothMin(-A, -B, Blend);
	}
}

FPlanetField::FPlanetField(int32 InSeed, int32 InColumns, int32 InRows)
	: Seed(InSeed)
	, Columns(FMath::Max(InColumns, 1))
	, Rows(FMath::Max(InRows + (InRows & 1), 2))
{
	Size.X = Columns * ColumnSpacing;
	Size.Y = FMath::RoundToDouble(Rows * ColumnSpacing * FMath::Sqrt(3.0) * 0.5 / GridUnit) * GridUnit;
	RowSpacing = Size.Y / Rows;

	Islands.SetNum(Columns * Rows);
	for (int32 Index = 0; Index < Islands.Num(); ++Index)
	{
		CreateIsland(Islands[Index], HashCell(Index % Columns, Index / Columns, 0, uint32(Seed)));
	}
}

void FPlanetField::CreateIsland(FPlanetIsland& Island, uint32 IslandSeed) const
{
	FRandomStream Random{int32(IslandSeed)};
	Island.Seed = IslandSeed;
	Island.Style = EPlanetIslandStyle(Random.RandHelper(int32(EPlanetIslandStyle::Count)));
	Island.Radius = Random.FRandRange(700.0, 1000.0);
	Island.Height = Random.FRandRange(150.0, 330.0);
	Island.Warp = Random.FRandRange(30.0, 90.0);

	const float Hue = Random.FRandRange(0.f, 360.f);
	Island.RockColor = FLinearColor(Hue, Random.FRandRange(0.25f, 0.55f), Random.FRandRange(0.25f, 0.45f)).HSVToLinearRGB();
	Island.TopColor = FLinearColor(FMath::Fmod(Hue + Random.FRandRange(90.f, 210.f), 360.f), Random.FRandRange(0.55f, 0.85f), Random.FRandRange(0.4f, 0.65f)).HSVToLinearRGB();

	auto RandomPoint = [&](double MaxDistance)
	{
		const double Angle = Random.FRandRange(0.0, UE_DOUBLE_TWO_PI);
		const double Distance = Island.Radius * MaxDistance * FMath::Sqrt(Random.FRand());
		return FVector(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, 0.0);
	};

	const int32 ArchCount = Island.Style == EPlanetIslandStyle::Arches ? 9 : 2;
	for (int32 Index = 0; Index < ArchCount; ++Index)
	{
		FPlanetArch& Arch = Island.Arches.AddDefaulted_GetRef();
		Arch.Center = RandomPoint(0.65) + FVector(0.0, 0.0, Random.FRandRange(0.0, Island.Height * 0.7));
		const double Angle = Random.FRandRange(0.0, UE_DOUBLE_TWO_PI);
		Arch.Axis = FVector(FMath::Cos(Angle), FMath::Sin(Angle), Random.FRandRange(-0.4, 0.4)).GetSafeNormal();
		Arch.Radius = Random.FRandRange(90.0, 230.0);
		Arch.Thickness = Random.FRandRange(18.0, 38.0);
	}

	const int32 SpireCount = Island.Style == EPlanetIslandStyle::Spires ? 22 : 3;
	for (int32 Index = 0; Index < SpireCount; ++Index)
	{
		FPlanetSpire& Spire = Island.Spires.AddDefaulted_GetRef();
		Spire.Base = RandomPoint(0.75) + FVector(0.0, 0.0, -60.0);
		Spire.Tip = Spire.Base + FVector(Random.FRandRange(-110.0, 110.0), Random.FRandRange(-110.0, 110.0), Random.FRandRange(260.0, 640.0));
		Spire.BaseRadius = Random.FRandRange(40.0, 85.0);
	}

	const int32 RockCount = Island.Style == EPlanetIslandStyle::Floating ? 24 : 3;
	for (int32 Index = 0; Index < RockCount; ++Index)
	{
		FPlanetFloatingRock& Rock = Island.FloatingRocks.AddDefaulted_GetRef();
		Rock.Center = RandomPoint(0.8) + FVector(0.0, 0.0, Random.FRandRange(300.0, 580.0));
		const double Radius = Random.FRandRange(25.0, 85.0);
		Rock.Radii = FVector(Radius * Random.FRandRange(0.8, 1.3), Radius * Random.FRandRange(0.8, 1.3), Radius * Random.FRandRange(0.4, 0.9));
	}
}

FVector2D FPlanetField::Wrap(const FVector2D& Position) const
{
	return FVector2D(WrapValue(Position.X, Size.X), WrapValue(Position.Y, Size.Y));
}

FVector2D FPlanetField::GetHexCenter(int32 Column, int32 Row) const
{
	return FVector2D((Column + 0.5 * (Row & 1)) * ColumnSpacing, Row * RowSpacing);
}

FPlanetHex FPlanetField::FindHex(const FVector2D& Position) const
{
	const FVector2D Wrapped = Wrap(Position);
	const int32 FirstRow = FMath::FloorToInt32(Wrapped.Y / RowSpacing);

	FPlanetHex Best;
	double BestDistance = TNumericLimits<double>::Max();
	for (int32 Row = FirstRow; Row <= FirstRow + 1; ++Row)
	{
		const int32 Column = FMath::RoundToInt32(Wrapped.X / ColumnSpacing - 0.5 * (Row & 1));
		const FVector2D FromCenter = Wrapped - GetHexCenter(Column, Row);
		const double Distance = FromCenter.SizeSquared();
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = { WrapIndex(Column, Columns), WrapIndex(Row, Rows), FromCenter };
		}
	}
	return Best;
}

float FPlanetField::Noise(const FVector& Position, double CellSize, uint32 Salt) const
{
	const FVector Cell = Position / CellSize;
	const FVector Floor(FMath::FloorToDouble(Cell.X), FMath::FloorToDouble(Cell.Y), FMath::FloorToDouble(Cell.Z));
	const float X = float(Cell.X - Floor.X);
	const float Y = float(Cell.Y - Floor.Y);
	const float Z = float(Cell.Z - Floor.Z);

	const int32 CountX = FMath::RoundToInt32(Size.X / CellSize);
	const int32 CountY = FMath::RoundToInt32(Size.Y / CellSize);
	const int32 X0 = WrapIndex(int64(Floor.X), CountX);
	const int32 Y0 = WrapIndex(int64(Floor.Y), CountY);
	const int32 X1 = X0 + 1 == CountX ? 0 : X0 + 1;
	const int32 Y1 = Y0 + 1 == CountY ? 0 : Y0 + 1;
	const int32 Z0 = int32(Floor.Z);
	const int32 Z1 = Z0 + 1;
	const uint32 NoiseSeed = uint32(Seed) * 31u + Salt;

	const float U = Fade(X);
	const float V = Fade(Y);
	const float W = Fade(Z);
	const float Bottom = FMath::Lerp(
		FMath::Lerp(Gradient(HashCell(X0, Y0, Z0, NoiseSeed), X, Y, Z), Gradient(HashCell(X1, Y0, Z0, NoiseSeed), X - 1.f, Y, Z), U),
		FMath::Lerp(Gradient(HashCell(X0, Y1, Z0, NoiseSeed), X, Y - 1.f, Z), Gradient(HashCell(X1, Y1, Z0, NoiseSeed), X - 1.f, Y - 1.f, Z), U), V);
	const float Top = FMath::Lerp(
		FMath::Lerp(Gradient(HashCell(X0, Y0, Z1, NoiseSeed), X, Y, Z - 1.f), Gradient(HashCell(X1, Y0, Z1, NoiseSeed), X - 1.f, Y, Z - 1.f), U),
		FMath::Lerp(Gradient(HashCell(X0, Y1, Z1, NoiseSeed), X, Y - 1.f, Z - 1.f), Gradient(HashCell(X1, Y1, Z1, NoiseSeed), X - 1.f, Y - 1.f, Z - 1.f), U), V);
	return FMath::Lerp(Bottom, Top, W);
}

float FPlanetField::Seabed(const FVector& Position) const
{
	const FVector Flat(Position.X, Position.Y, 100.0);
	const float Height = -115.f + 55.f * Noise(Flat, 1024.0, 1) + 14.f * Noise(Flat, 256.0, 2) + 3.f * Noise(Flat, 64.0, 3);
	return FMath::Clamp(Height, -185.f, -45.f);
}

float FPlanetField::Sample(const FVector& Position) const
{
	const float SeabedHeight = Seabed(Position);
	const float SeabedDistance = float(Position.Z) - SeabedHeight;

	const FPlanetHex Hex = FindHex(FVector2D(Position));
	const FPlanetIsland& Island = GetIsland(Hex.Column, Hex.Row);
	const double FromCenter = Hex.FromCenter.Size();
	if (FromCenter >= Island.Radius * IslandReach)
	{
		return SeabedDistance;
	}

	const FVector Flat(Position.X, Position.Y, 300.0);
	const double Shore = Island.Radius * FMath::Clamp(1.0 + 0.45 * Noise(Flat, 512.0, 4) + 0.15 * Noise(Flat, 128.0, 5), 0.6, IslandReach);
	const float Edge = float(FMath::Clamp(1.0 - FromCenter / Shore, 0.0, 1.0));
	if (Edge <= 0.f)
	{
		return SeabedDistance;
	}

	const float Mask = FMath::SmoothStep(0.f, 0.45f, Edge);
	const FVector Warped = Position + Island.Warp * Mask * FVector(Noise(Position, 256.0, 6), Noise(Position, 256.0, 7), 0.6 * Noise(Position, 256.0, 8));
	const FVector WarpedFlat(Warped.X, Warped.Y, 500.0);

	const float Ridge = 1.f - FMath::Abs(Noise(WarpedFlat, 512.0, 9));
	const float Hills = 0.5f + 0.5f * Noise(WarpedFlat, 256.0, 10);
	float Peak = float(Island.Height) * (0.15f + 0.6f * Ridge * Ridge * Hills + 0.25f * Mask);
	if (Island.Style == EPlanetIslandStyle::Terraces)
	{
		const float Step = 38.f;
		const float Level = Peak / Step;
		const float Base = FMath::FloorToFloat(Level);
		Peak = Step * (Base + FMath::SmoothStep(0.65f, 1.f, Level - Base));
	}

	const float Height = FMath::Lerp(SeabedHeight, Peak, Mask);
	float Distance = (float(Position.Z) - Height) * FMath::Lerp(1.f, 0.6f, Mask);
	Distance -= Mask * (42.f * Noise(Warped, 128.0, 11) + 18.f * Noise(Warped, 64.0, 12) + 6.f * Noise(Position, 32.0, 13));

	const FVector Local = FVector(Hex.FromCenter, 0.0) + (Warped - Position) * 0.6 + FVector(0.0, 0.0, Position.Z);
	const float Roughness = 9.f * Noise(Position, 32.0, 14);

	for (const FPlanetArch& Arch : Island.Arches)
	{
		const FVector Offset = Local - Arch.Center;
		const double AlongAxis = Offset | Arch.Axis;
		const double InPlane = (Offset - Arch.Axis * AlongAxis).Size() - Arch.Radius;
		Distance = SmoothMin(Distance, float(FMath::Sqrt(AlongAxis * AlongAxis + InPlane * InPlane) - Arch.Thickness) + Roughness, 30.f);
	}

	for (const FPlanetSpire& Spire : Island.Spires)
	{
		const FVector Direction = Spire.Tip - Spire.Base;
		const double Along = FMath::Clamp(((Local - Spire.Base) | Direction) / Direction.SizeSquared(), 0.0, 1.0);
		const double Radius = FMath::Lerp(Spire.BaseRadius, 7.0, FMath::Pow(Along, 0.7));
		Distance = SmoothMin(Distance, float((Local - Spire.Base - Direction * Along).Size() - Radius) * 0.9f + Roughness * 0.6f, 35.f);
	}

	if (Island.Style == EPlanetIslandStyle::Sponge)
	{
		const FVector Angle = Warped * (UE_DOUBLE_TWO_PI / 256.0);
		const double Gyroid = FMath::Sin(Angle.X) * FMath::Cos(Angle.Y) + FMath::Sin(Angle.Y) * FMath::Cos(Angle.Z) + FMath::Sin(Angle.Z) * FMath::Cos(Angle.X);
		const float Holes = float(0.5 - FMath::Abs(Gyroid)) * 28.f - 60.f * (1.f - Mask);
		Distance = SmoothMax(Distance, Holes, 10.f);
	}

	const FVector CavePosition(Warped.X, Warped.Y, Warped.Z * 1.6);
	const float TunnelA = Noise(CavePosition, 128.0, 15);
	const float TunnelB = Noise(CavePosition, 128.0, 16);
	const float Tunnel = (FMath::Sqrt(TunnelA * TunnelA + TunnelB * TunnelB) - 0.13f) * 90.f + 60.f * (1.f - FMath::Min(Mask * 2.f, 1.f));
	Distance = SmoothMax(Distance, -Tunnel, 8.f);

	for (const FPlanetFloatingRock& Rock : Island.FloatingRocks)
	{
		const FVector Offset = Local - Rock.Center;
		const float RockDistance = float(((Offset / Rock.Radii).Size() - 1.0) * Rock.Radii.GetMin());
		Distance = FMath::Min(Distance, RockDistance + Roughness);
	}

	return FMath::Min(Distance, float(Position.Z - MinZ - 5.0));
}

FLinearColor FPlanetField::GetColor(const FVector& Position, const FVector3f& Normal) const
{
	const FPlanetHex Hex = FindHex(FVector2D(Position));
	const FPlanetIsland& Island = GetIsland(Hex.Column, Hex.Row);
	const float Variation = 0.5f + 0.5f * Noise(Position, 64.0, 20);
	const float Layers = 0.5f + 0.5f * FMath::Sin(float(Position.Z) * 0.22f + 4.f * Noise(Position, 128.0, 21));

	const FLinearColor Sand(0.16f, 0.13f, 0.17f);
	const float IslandAmount = FMath::Clamp(float(Island.Radius * IslandReach - Hex.FromCenter.Size()) / 250.f, 0.f, 1.f);
	FLinearColor Color = Island.RockColor * (0.6f + 0.5f * Layers) * (0.8f + 0.4f * Variation);
	const float Top = FMath::SmoothStep(0.55f, 0.8f, Normal.Z + 0.25f * (Variation - 0.5f)) * FMath::SmoothStep(2.f, 14.f, float(Position.Z));
	Color = FMath::Lerp(Color, Island.TopColor * (0.7f + 0.5f * Variation), Top);
	const float Depth = FMath::SmoothStep(4.f, -30.f, float(Position.Z));
	Color = FMath::Lerp(Color, Sand * (0.7f + 0.6f * Variation), FMath::Max(1.f - IslandAmount, Depth * 0.5f));
	Color.A = 1.f;
	return Color;
}

bool FPlanetField::MayContainSurface(const FBox& Box) const
{
	if (Box.Min.Z > MaxZ || Box.Max.Z < MinZ)
	{
		return false;
	}
	if (Box.Min.Z <= -40.0 && Box.Max.Z >= -190.0)
	{
		return true;
	}

	const FVector2D Center(Box.GetCenter());
	const double HalfDiagonal = FVector2D(Box.GetExtent()).Size();
	const FPlanetHex Hex = FindHex(Center);
	for (int32 Row = -1; Row <= 1; ++Row)
	{
		for (int32 Column = -1; Column <= 1; ++Column)
		{
			const FPlanetHex Neighbor = FindHex(Center - Hex.FromCenter + FVector2D((Column + 0.5 * (Row & 1)) * ColumnSpacing, Row * RowSpacing));
			const FVector2D ToNeighbor = FVector2D((Column + 0.5 * (Row & 1)) * ColumnSpacing, Row * RowSpacing) - Hex.FromCenter;
			if (ToNeighbor.Size() <= GetIsland(Neighbor.Column, Neighbor.Row).Radius * IslandReach + HalfDiagonal)
			{
				return true;
			}
		}
	}
	return false;
}
