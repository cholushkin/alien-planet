#include "SectorGrid.h"
#include "SuperFlight.h"
#include "DrawDebugHelpers.h"

namespace
{
	constexpr double RowSpacing = UE_DOUBLE_SQRT_3 * 0.5;
}

FIntPoint FSectorGrid::FindSector(const FVector2D& Position) const
{
	const int32 NearestRow = FMath::RoundToInt32(Position.Y / (Width * RowSpacing));
	FIntPoint Nearest = FIntPoint::ZeroValue;
	double NearestDistance = TNumericLimits<double>::Max();
	for (int32 Row = NearestRow - 1; Row <= NearestRow + 1; ++Row)
	{
		const FIntPoint Sector(FMath::RoundToInt32(Position.X / Width - 0.5 * (Row & 1)), Row);
		const double Distance = FVector2D::DistSquared(GetCenter(Sector), Position);
		if (Distance < NearestDistance)
		{
			Nearest = Sector;
			NearestDistance = Distance;
		}
	}
	return Nearest;
}

FVector2D FSectorGrid::GetCenter(const FIntPoint& Sector) const
{
	return FVector2D(Sector.X + 0.5 * (Sector.Y & 1), Sector.Y * RowSpacing) * Width;
}

FVector2D FSectorGrid::GetCorner(const FIntPoint& Sector, int32 Corner) const
{
	const double Angle = Corner * UE_DOUBLE_PI / 3.0;
	return GetCenter(Sector) + FVector2D(FMath::Sin(Angle), FMath::Cos(Angle)) * (Width / UE_DOUBLE_SQRT_3);
}

double FSectorGrid::GetBorderDistance(const FVector2D& Position) const
{
	const FVector2D Offset = Position - GetCenter(FindSector(Position));
	double Farthest = 0.0;
	for (int32 Side = 0; Side < 3; ++Side)
	{
		const double Angle = Side * UE_DOUBLE_PI / 3.0;
		Farthest = FMath::Max(Farthest, FMath::Abs(Offset | FVector2D(FMath::Cos(Angle), FMath::Sin(Angle))));
	}
	return Width * 0.5 - Farthest;
}

void FSectorGrid::DrawBorders(const UWorld* World, const FVector2D& Viewer) const
{
#if ENABLE_DRAW_DEBUG
	constexpr int32 Range = 3;
	constexpr double Bottom = -200.0;
	constexpr double AboveWater = 40.0;
	constexpr double Top = 800.0;
	constexpr float Thickness = 600.f;
	auto DrawLine = [&](const FVector& Start, const FVector& End)
	{
		DrawDebugLine(World, Start * MetersToUnits, End * MetersToUnits, FColor::Red, false, -1.f, 0, Thickness);
	};

	const FIntPoint Middle = FindSector(Viewer);
	for (int32 Row = -Range; Row <= Range; ++Row)
	{
		for (int32 Column = -Range; Column <= Range; ++Column)
		{
			const FIntPoint Sector = Middle + FIntPoint(Column, Row);
			for (int32 Corner = 0; Corner < 6; ++Corner)
			{
				const FVector2D Start = GetCorner(Sector, Corner);
				const FVector2D End = GetCorner(Sector, Corner + 1);
				DrawLine(FVector(Start, AboveWater), FVector(End, AboveWater));
				DrawLine(FVector(Start, Top), FVector(End, Top));
				DrawLine(FVector(Start, Bottom), FVector(Start, Top));
			}
		}
	}
#endif
}
