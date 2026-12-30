#include "TerrainChunkComponent.h"
#include "SuperFlight.h"
#include "Chaos/ChaosArchive.h"
#include "Chaos/TriangleMeshImplicitObject.h"
#include "Engine/CollisionProfile.h"
#include "PhysicsEngine/BodySetup.h"
#include "Serialization/MemoryWriter.h"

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
	CollisionMemory = 0;
	if (bSuccess && FinishedBodySetup)
	{
		for (const Chaos::FTriangleMeshImplicitObjectPtr& Shape : FinishedBodySetup->TriMeshGeometries)
		{
			if (Shape)
			{
				TArray<uint8> Bytes;
				FMemoryWriter Writer(Bytes);
				Chaos::FChaosArchive Archive(Writer);
				Shape->Serialize(Archive);
				CollisionMemory += Bytes.Num();
			}
		}
	}
}

void UTerrainChunkComponent::Show()
{
	SetVisibility(true);
	SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
}
