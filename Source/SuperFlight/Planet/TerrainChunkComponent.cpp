#include "TerrainChunkComponent.h"
#include "SuperFlight.h"
#include "Engine/CollisionProfile.h"

UTerrainChunkComponent::UTerrainChunkComponent()
{
	bDeferCollisionUpdates = true;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
	SetTangentsType(EDynamicMeshComponentTangentsMode::NoTangents);
	SetVisibility(false);
}

void UTerrainChunkComponent::PrepareCollision()
{
	CollisionStart = FPlatformTime::Seconds();
	bUseAsyncCooking = true;
	bEnableComplexCollision = true;
	CollisionType = CTF_UseComplexAsSimple;
	UpdateCollision(false);
}

void UTerrainChunkComponent::FinishPhysicsAsyncCook(bool bSuccess, UBodySetup* FinishedBodySetup)
{
	Super::FinishPhysicsAsyncCook(bSuccess, FinishedBodySetup);
	UE_CLOG(!bSuccess, LogSuperFlight, Warning, TEXT("Collision of a terrain chunk could not be prepared."));
	CollisionTime = FPlatformTime::Seconds() - CollisionStart;
}

void UTerrainChunkComponent::Show()
{
	SetVisibility(true);
	SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
}
