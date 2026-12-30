#include "FlightBeamComponent.h"
#include "PlanetSubsystem.h"
#include "SuperFlight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float MeshSize = 100.f;
	constexpr double DepthBelowSea = 10.0;

	void SetUpEffect(UPrimitiveComponent& Component)
	{
		Component.SetMobility(EComponentMobility::Movable);
		Component.SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component.SetGenerateOverlapEvents(false);
		Component.SetCanEverAffectNavigation(false);
		Component.CastShadow = false;
		Component.bReceivesDecals = false;
		Component.bVisibleInRayTracing = false;
		Component.bAffectDynamicIndirectLighting = false;
		Component.bAffectDistanceFieldLighting = false;
	}
}

UFlightBeamComponent::UFlightBeamComponent()
{
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> BeamMaterial(TEXT("/Game/Flight/M_FlightBeam.M_FlightBeam"));
	SetStaticMesh(Plane.Get());
	SetMaterial(0, BeamMaterial.Get());
	BeamMesh = Cylinder.Get();

	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
	SetUsingAbsoluteRotation(true);
	SetUsingAbsoluteScale(true);
	SetVisibleFlag(false);
	SetUpEffect(*this);
}

void UFlightBeamComponent::Show()
{
	if (!GetMaterial(0))
	{
		UE_LOG(LogSuperFlight, Error, TEXT("The flight beam has no material, so it is not shown. Restore Content/Flight/M_FlightBeam."));
		return;
	}
	if (!Beam)
	{
		Beam = NewObject<UStaticMeshComponent>(this);
		SetUpEffect(*Beam);
		Beam->SetStaticMesh(BeamMesh);
		Beam->SetMaterial(0, GetMaterial(0));
		Beam->SetupAttachment(this);
		Beam->RegisterComponent();
	}
	SetLook(*CreateDynamicMaterialInstance(0), true);
	SetLook(*Beam->CreateDynamicMaterialInstance(0), false);
	ClearInstances();
	SetLength(FindLength());
	SetVisibility(true, true);
	SetComponentTickEnabled(true);
}

void UFlightBeamComponent::Hide()
{
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void UFlightBeamComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (Beam && IsVisible())
	{
		SetLength(FindLength());
	}
}

float UFlightBeamComponent::FindLength() const
{
	const FVector Start = GetComponentLocation();
	double Length = MaxLength;
	FHitResult Hit;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(FlightBeam), false, GetOwner());
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, Start - FVector(0.0, 0.0, MaxLength), ECC_Visibility, Params))
	{
		Length = Hit.Distance;
	}

	const UPlanetSubsystem* Planet = GetWorld()->GetSubsystem<UPlanetSubsystem>();
	const double DepthToSea = Start.Z + DepthBelowSea * MetersToUnits;
	if (Planet && Planet->HasPlanet() && DepthToSea > 0.0)
	{
		Length = FMath::Min(Length, DepthToSea);
	}
	return Length;
}

void UFlightBeamComponent::SetLength(float Length)
{
	Beam->SetRelativeLocation(FVector(0.0, 0.0, -Length * 0.5));
	Beam->SetRelativeScale3D(FVector(BeamRadius * 2.f, BeamRadius * 2.f, FMath::Max(Length, 1.f)) / MeshSize);

	const int32 RingCount = FMath::FloorToInt32(Length / RingSpacing);
	const FVector RingScale(RingRadius * 2.f / MeshSize, RingRadius * 2.f / MeshSize, 1.0);
	TArray<FTransform> NewRings;
	for (int32 Index = GetInstanceCount(); Index < RingCount; ++Index)
	{
		NewRings.Emplace(FQuat::Identity, FVector(0.0, 0.0, -(Index + 1) * RingSpacing), RingScale);
	}
	if (NewRings.Num())
	{
		AddInstances(NewRings, false);
	}
	while (GetInstanceCount() > RingCount)
	{
		RemoveInstance(GetInstanceCount() - 1);
	}
}

void UFlightBeamComponent::SetLook(UMaterialInstanceDynamic& Look, bool bRing) const
{
	Look.SetScalarParameterValue(TEXT("Ring"), bRing ? 1.f : 0.f);
	Look.SetScalarParameterValue(TEXT("Hole"), RingHole);
	Look.SetScalarParameterValue(TEXT("Spin"), FMath::DegreesToRadians(SpinSpeed));
	Look.SetVectorParameterValue(TEXT("Color"), Color);
	Look.SetScalarParameterValue(TEXT("Brightness"), Brightness);
	Look.SetScalarParameterValue(TEXT("Opacity"), bRing ? RingOpacity : BeamOpacity);
	Look.SetScalarParameterValue(TEXT("NearOpacity"), NearOpacity);
	Look.SetScalarParameterValue(TEXT("FadeStart"), FadeStart);
	Look.SetScalarParameterValue(TEXT("FadeEnd"), FMath::Max(FadeEnd, FadeStart + 1.f));
}
