#include "OceanSurfaceComponent.h"
#include "OceanBubbleComponent.h"
#include "OceanMesh.h"
#include "PlanetTerrain.h"
#include "SuperFlight.h"
#include "DrawDebugHelpers.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TextureResource.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr int32 WaveRows = 5;
	constexpr double RockMapSnap = 256.0;
	constexpr double RockMapMove = 512.0;

	FOceanSwell GetBubbleSwell(const AActor* Owner)
	{
		const UOceanBubbleComponent* Bubble = Owner ? Owner->FindComponentByClass<UOceanBubbleComponent>() : nullptr;
		return Bubble ? Bubble->GetSwell() : FOceanSwell();
	}
}

UOceanSurfaceComponent::UOceanSurfaceComponent()
{
	static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> OceanMaterial(TEXT("/Game/Ocean/M_Ocean.M_Ocean"));
	static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> OceanBelowMaterial(TEXT("/Game/Ocean/M_OceanBelow.M_OceanBelow"));
	SurfaceMaterial = OceanMaterial.Get();
	BelowMaterial = OceanBelowMaterial.Get();

	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
	SetTangentsType(EDynamicMeshComponentTangentsMode::NoTangents);
	CastShadow = false;
	bVisibleInRayTracing = false;
	bAffectDynamicIndirectLighting = false;
	bAffectDistanceFieldLighting = false;
}

void UOceanSurfaceComponent::Start(const TSharedRef<const FPlanetTerrain>& InTerrain)
{
	Terrain = InTerrain;
	SetMesh(OceanMesh::Build(FOceanWaves::FinestCell, MetersToUnits));

	WaveTexture = UTexture2D::CreateTransient(FOceanWaves::Num, WaveRows, PF_A32B32G32R32F);
	WaveTexture->SRGB = false;
	WaveTexture->Filter = TF_Nearest;
	WaveTexture->UpdateResource();

	if (SurfaceMaterial && BelowMaterial)
	{
		Surface = UMaterialInstanceDynamic::Create(SurfaceMaterial, this);
		Below = UMaterialInstanceDynamic::Create(BelowMaterial, this);
		Surface->SetTextureParameterValue(TEXT("Waves"), WaveTexture);
		Below->SetTextureParameterValue(TEXT("Waves"), WaveTexture);
	}
	SetMaterial(0, Surface);
}

void UOceanSurfaceComponent::SetTerrain(const TSharedRef<const FPlanetTerrain>& InTerrain)
{
	Terrain = InTerrain;
	RockMapTask = {};
	bRockMapOutdated = true;
}

FBoxSphereBounds UOceanSurfaceComponent::CalcBounds(const FTransform& LocalToWorld) const
{
	return Super::CalcBounds(LocalToWorld).ExpandBy(50.0 * MetersToUnits);
}

void UOceanSurfaceComponent::UpdateSurface(const FVector2D& Viewer, const FVector& Camera, const TArray<FOceanSphere>& InSpheres)
{
	Spheres = InSpheres;
	Moods.Calm = { SwellHeight, ChopHeight, 0.0, RippleHeight, Sharpness };
	Moods.Angry = { AngrySwellHeight, AngryChopHeight, 0.0, AngryRippleHeight, AngrySharpness };
	Moods.SyncHeight = SyncHeight;
	Moods.WatchingHeight = WatchingHeight;
	Waves = FOceanWaves(WaveSpeed);
	UpdateRockMap(Viewer);

	const double Time = GetWorld()->GetTimeSeconds();
	const FVector2D Origin(FMath::GridSnap(Viewer.X, FOceanWaves::FinestCell), FMath::GridSnap(Viewer.Y, FOceanWaves::FinestCell));
	SetWorldLocation(FVector(Origin, 0.0) * MetersToUnits);
	ResetSceneVelocity();
	SendWaves(Origin, Time);
	LastTime = Time;

	const bool bNowUnderwater = Camera.Z < GetWaterHeight(FVector2D(Camera));
	if (bNowUnderwater != bUnderwater)
	{
		bUnderwater = bNowUnderwater;
		SetMaterial(0, bUnderwater ? Below : Surface);
	}
}

double UOceanSurfaceComponent::GetWaterHeight(const FVector2D& Position) const
{
	return Waves.GetHeight(Position, LastTime, [this](const FVector2D& At) { return GetShape(At); }) + GetBubbleSwell(GetOwner()).GetHeight(Position);
}

FOceanWaveShape UOceanSurfaceComponent::GetShape(const FVector2D& Position) const
{
	return FOceanWaveShape(Moods.Blend(FOceanSphere::GetMoodAt(Spheres, Position))).LimitToRock(RockMap.Sample(Position));
}

void UOceanSurfaceComponent::UpdateRockMap(const FVector2D& Viewer)
{
	const FVector2D Center(FMath::GridSnap(Viewer.X, RockMapSnap), FMath::GridSnap(Viewer.Y, RockMapSnap));
	const double Distance = RockMap.Distances.IsEmpty() ? TNumericLimits<double>::Max() : (Viewer - RockMap.Center).GetAbsMax();
	if (Distance > FOceanRockMap::Size * 0.5)
	{
		RockMapTask = {};
		bRockMapOutdated = false;
		UseRockMap(FOceanRockMap::Build(*Terrain, Center));
		return;
	}
	if (RockMapTask.IsValid())
	{
		if (RockMapTask.IsCompleted())
		{
			UseRockMap(MoveTemp(RockMapTask.GetResult()));
			RockMapTask = {};
		}
		return;
	}
	if (bRockMapOutdated || Distance > RockMapMove)
	{
		bRockMapOutdated = false;
		RockMapTask = UE::Tasks::Launch(UE_SOURCE_LOCATION, [Terrain = Terrain, Center] { return FOceanRockMap::Build(*Terrain, Center); }, UE::Tasks::ETaskPriority::BackgroundNormal);
	}
}

void UOceanSurfaceComponent::UseRockMap(FOceanRockMap&& Map)
{
	RockMap = MoveTemp(Map);
	RockTexture = UTexture2D::CreateTransient(FOceanRockMap::Resolution, FOceanRockMap::Resolution, PF_R16F);
	RockTexture->SRGB = false;
	RockTexture->Filter = TF_Bilinear;
	RockTexture->AddressX = TA_Clamp;
	RockTexture->AddressY = TA_Clamp;
	FTexture2DMipMap& Mip = RockTexture->GetPlatformData()->Mips[0];
	FMemory::Memcpy(Mip.BulkData.Lock(LOCK_READ_WRITE), RockMap.Distances.GetData(), RockMap.Distances.Num() * sizeof(FFloat16));
	Mip.BulkData.Unlock();
	RockTexture->UpdateResource();
	if (Surface && Below)
	{
		Surface->SetTextureParameterValue(TEXT("Rock"), RockTexture);
		Below->SetTextureParameterValue(TEXT("Rock"), RockTexture);
	}
}

void UOceanSurfaceComponent::SendWaves(const FVector2D& Origin, double Time)
{
	FVector4f* Pixels = new FVector4f[FOceanWaves::Num * WaveRows];
	for (int32 Index = 0; Index < FOceanWaves::Num; ++Index)
	{
		const FOceanWave& Wave = Waves[Index];
		Pixels[Index] = FVector4f(Wave.Direction.X, Wave.Direction.Y, Wave.WaveNumber, Wave.Share);
		Pixels[Index + FOceanWaves::Num] = FVector4f(float(Wave.Group), Waves.GetPhase(Index, Origin, Time), Waves.GetPhase(Index, Origin, LastTime), Wave.Length);
	}
	FMemory::Memzero(Pixels + FOceanWaves::Num * 2, FOceanWaves::Num * (WaveRows - 2) * sizeof(FVector4f));

	FVector4f* Values = Pixels + FOceanWaves::Num * 2;
	Values[0] = FVector4f(Moods.Calm.SwellHeight, Moods.Calm.ChopHeight, Moods.Calm.RippleHeight, Moods.Calm.Sharpness);
	Values[1] = FVector4f(Moods.Angry.SwellHeight, Moods.Angry.ChopHeight, Moods.Angry.RippleHeight, Moods.Angry.Sharpness);
	Values[2] = FVector4f(Moods.SyncHeight, Moods.WatchingHeight, FMath::Fmod(Time / PulseTime, 1.0), FMath::Fmod(Time / BeatTime, 1.0));
	Values[3] = FVector4f(Spheres.Num(), PulseRings, EyeRing, 0.f);
	for (int32 Group = 0; Group < int32(EOceanWaveGroup::Num); ++Group)
	{
		Values[4][Group] = FOceanWaves::GetGroupSteepness(EOceanWaveGroup(Group));
	}

	const FOceanSwell Swell = GetBubbleSwell(GetOwner());
	const FVector2D SwellCenter = Swell.Center - Origin;
	Values[5] = FVector4f(SwellCenter.X, SwellCenter.Y, Swell.DomeHeight, Swell.DomeRadius);
	Values[6] = FVector4f(Swell.RingRadius, Swell.RingWidth, Swell.RingHeight, FMath::Min(Swell.RingHeight, 1.0));

	static_assert(FOceanSphere::MaxActive <= FOceanWaves::Num);
	FVector4f* Balls = Pixels + FOceanWaves::Num * 3;
	FVector4f* Tones = Pixels + FOceanWaves::Num * 4;
	for (int32 Index = 0; Index < Spheres.Num(); ++Index)
	{
		const FOceanSphere& Sphere = Spheres[Index];
		Balls[Index] = FVector4f(FVector3f(Sphere.Center - FVector(Origin, 0.0)), Sphere.Radius);
		Tones[Index] = FVector4f(Sphere.Mood.Attention, Sphere.Mood.Agitation, Sphere.Mood.Sync, Sphere.GetEdge());
	}

	const FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, FOceanWaves::Num, WaveRows);
	WaveTexture->UpdateTextureRegions(0, 1, Region, FOceanWaves::Num * sizeof(FVector4f), sizeof(FVector4f), reinterpret_cast<uint8*>(Pixels),
		[](uint8* Data, const FUpdateTextureRegion2D* Regions)
		{
			delete[] reinterpret_cast<FVector4f*>(Data);
			delete Regions;
		});

	if (Surface && Below)
	{
		const FVector2D Offset = Origin - RockMap.Center;
		const FLinearColor Area(Offset.X, Offset.Y, 1.0 / FOceanRockMap::Size, 0.f);
		Surface->SetVectorParameterValue(TEXT("Area"), Area);
		Below->SetVectorParameterValue(TEXT("Area"), Area);
	}
}

void UOceanSurfaceComponent::DrawDebug(const FVector2D& Viewer) const
{
#if ENABLE_DRAW_DEBUG
	for (const FOceanSphere& Sphere : Spheres)
	{
		const FOceanMood& Mood = Sphere.Mood;
		const FColor Color = FLinearColor(Mood.Agitation, Mood.Attention, FMath::Max(Mood.Sync, Mood.Attention)).ToFColor(true);
		DrawDebugSphere(GetWorld(), Sphere.Center * MetersToUnits, Sphere.Radius * MetersToUnits, 32, Color, false, -1.f, 0, 60.f);
	}

	constexpr int32 Range = 12;
	constexpr double Spacing = 5.0;
	for (int32 Y = -Range; Y <= Range; ++Y)
	{
		for (int32 X = -Range; X <= Range; ++X)
		{
			const FVector2D Position = FVector2D(FMath::GridSnap(Viewer.X, Spacing), FMath::GridSnap(Viewer.Y, Spacing)) + FVector2D(X, Y) * Spacing;
			DrawDebugSphere(GetWorld(), FVector(Position, GetWaterHeight(Position)) * MetersToUnits, 15.f, 8, FColor::Yellow);
		}
	}
#endif
}
