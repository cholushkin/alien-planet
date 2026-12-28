#pragma once

#include "DynamicMesh/DynamicMesh3.h"

namespace OceanMesh
{
	constexpr int32 Cells = 128;
	constexpr int32 Levels = 8;
	constexpr double BorderDistance = 250000.0;

	UE::Geometry::FDynamicMesh3 Build(double FinestCell, double Scale);
}
