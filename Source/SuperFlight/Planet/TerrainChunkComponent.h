#pragma once

#include "CoreMinimal.h"
#include "Components/DynamicMeshComponent.h"
#include "TerrainChunkComponent.generated.h"

UCLASS()
class UTerrainChunkComponent : public UDynamicMeshComponent
{
	GENERATED_BODY()

public:
	UTerrainChunkComponent();

	void PrepareCollision();
	bool IsCollisionPrepared() const { return CollisionTime >= 0.0; }
	double GetCollisionTime() const { return CollisionTime; }
	int64 GetCollisionMemory() const { return CollisionMemory; }
	void Show();

	bool bIsSynTex = false;

protected:
	virtual void FinishPhysicsAsyncCook(bool bSuccess, UBodySetup* FinishedBodySetup) override;

private:
	double CollisionStart = 0.0;
	double CollisionTime = -1.0;
	int64 CollisionMemory = 0;
};
