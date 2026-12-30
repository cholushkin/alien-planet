#pragma once

#include "CoreMinimal.h"

class UWorld;

struct FSectorGrid
{
	double Width = 0.0;

	FIntPoint FindSector(const FVector2D& Position) const;
	FVector2D GetCenter(const FIntPoint& Sector) const;
	FVector2D GetCorner(const FIntPoint& Sector, int32 Corner) const;
	double GetBorderDistance(const FVector2D& Position) const;
	void DrawBorders(const UWorld* World, const FVector2D& Viewer) const;
};
