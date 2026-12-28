#include "OceanSpheres.h"

namespace
{
	constexpr double EdgeShare = 0.5;
	constexpr double SmallestEdge = 75.0;
}

double FOceanSphere::GetEdge() const
{
	return FMath::Max(Radius * EdgeShare, SmallestEdge);
}

double FOceanSphere::GetWeight(const FVector2D& Position) const
{
	return 1.0 - FMath::SmoothStep(Radius - GetEdge(), Radius, FVector::Distance(FVector(Position, 0.0), Center));
}

FOceanMood FOceanSphere::GetMoodAt(TConstArrayView<FOceanSphere> Spheres, const FVector2D& Position)
{
	FOceanMood Rest = { 1.0, 1.0, 1.0 };
	for (const FOceanSphere& Sphere : Spheres)
	{
		const double Weight = Sphere.GetWeight(Position);
		Rest.Attention *= 1.0 - Sphere.Mood.Attention * Weight;
		Rest.Agitation *= 1.0 - Sphere.Mood.Agitation * Weight;
		Rest.Sync *= 1.0 - Sphere.Mood.Sync * Weight;
	}
	return { (1.0 - Rest.Attention) * Rest.Agitation, 1.0 - Rest.Agitation, 1.0 - Rest.Sync };
}
