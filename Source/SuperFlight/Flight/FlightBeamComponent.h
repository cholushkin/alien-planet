#pragma once

#include "CoreMinimal.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "FlightBeamComponent.generated.h"

class UMaterialInstanceDynamic;

UCLASS()
class UFlightBeamComponent : public UInstancedStaticMeshComponent
{
	GENERATED_BODY()

public:
	UFlightBeamComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	void Show();
	void Hide();

	UPROPERTY(EditAnywhere, Category="Flight Beam", meta=(ClampMin="1", Units="cm"))
	float BeamRadius = 9.f;

	UPROPERTY(EditAnywhere, Category="Flight Beam", meta=(ClampMin="100", Units="cm"))
	float MaxLength = 100000.f;

	UPROPERTY(EditAnywhere, Category="Flight Beam", meta=(ClampMin="20", Units="cm"))
	float RingSpacing = 200.f;

	UPROPERTY(EditAnywhere, Category="Flight Beam", meta=(ClampMin="1", Units="cm"))
	float RingRadius = 65.f;

	UPROPERTY(EditAnywhere, Category="Flight Beam", meta=(ClampMin="0", ClampMax="0.95"))
	float RingHole = 0.5f;

	UPROPERTY(EditAnywhere, Category="Flight Beam", meta=(Units="deg/s"))
	float SpinSpeed = 90.f;

	UPROPERTY(EditAnywhere, Category="Flight Beam")
	FLinearColor Color = FLinearColor(0.15f, 0.75f, 1.f);

	UPROPERTY(EditAnywhere, Category="Flight Beam", meta=(ClampMin="0"))
	float Brightness = 1.6f;

	UPROPERTY(EditAnywhere, Category="Flight Beam", meta=(ClampMin="0", ClampMax="1"))
	float BeamOpacity = 0.35f;

	UPROPERTY(EditAnywhere, Category="Flight Beam", meta=(ClampMin="0", ClampMax="1"))
	float RingOpacity = 0.55f;

	/** Share of the full opacity that is left next to the character */
	UPROPERTY(EditAnywhere, Category="Flight Beam|Fade", meta=(ClampMin="0", ClampMax="1"))
	float NearOpacity = 0.08f;

	/** Distance below the character where the effect starts to appear */
	UPROPERTY(EditAnywhere, Category="Flight Beam|Fade", meta=(ClampMin="0", Units="cm"))
	float FadeStart = 100.f;

	/** Distance below the character where the effect is fully visible */
	UPROPERTY(EditAnywhere, Category="Flight Beam|Fade", meta=(ClampMin="1", Units="cm"))
	float FadeEnd = 1200.f;

private:
	float FindLength() const;
	void SetLength(float Length);
	void SetLook(UMaterialInstanceDynamic& Look, bool bRing) const;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> BeamMesh;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Beam;
};
