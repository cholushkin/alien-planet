#include "PlanetChunkComponent.h"
#include "Engine/CollisionProfile.h"

void UPlanetChunkComponent::BuildCollision()
{
	bUseAsyncCooking = true;
	bEnableComplexCollision = true;
	CollisionType = CTF_UseComplexAsSimple;
	UpdateCollision(false);
}

void UPlanetChunkComponent::FinishPhysicsAsyncCook(bool bSuccess, UBodySetup* FinishedBodySetup)
{
	Super::FinishPhysicsAsyncCook(bSuccess, FinishedBodySetup);
	SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	bCollisionReady = true;
}
