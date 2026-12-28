#pragma once

#include "CoreMinimal.h"
#include "Components/DynamicMeshComponent.h"
#include "PlanetChunkComponent.generated.h"

UCLASS()
class UPlanetChunkComponent : public UDynamicMeshComponent
{
	GENERATED_BODY()

public:
	void BuildCollision();
	bool IsCollisionReady() const { return bCollisionReady; }

protected:
	virtual void FinishPhysicsAsyncCook(bool bSuccess, UBodySetup* FinishedBodySetup) override;

private:
	bool bCollisionReady = false;
};
