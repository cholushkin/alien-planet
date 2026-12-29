#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "HAL/IConsoleManager.h"
#include "OceanBubble.h"
#include "OceanBubbleComponent.generated.h"

class UMaterialInstanceDynamic;

enum class EOceanBubbleKind : uint8
{
	Soap,
	Coral,
	Crystal,
	Gemmarium
};

UCLASS()
class UOceanBubbleComponent : public UStaticMeshComponent
{
	GENERATED_BODY()

public:
	UOceanBubbleComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	void Launch(const FVector2D& Position, EOceanBubbleKind Kind = EOceanBubbleKind::Soap);
	void Pop();
	const FOceanSwell& GetSwell() const { return Swell; }

	UPROPERTY(EditAnywhere, Category="Bubble", meta=(ClampMin="10", Units="m"))
	float BubbleRadius = 100.f;

	UPROPERTY(EditAnywhere, Category="Bubble", meta=(ClampMin="0", Units="m"))
	float FlyHeight = 250.f;

	UPROPERTY(EditAnywhere, Category="Bubble", meta=(ClampMin="100", Units="m"))
	float LaunchDistance = 1200.f;

	UPROPERTY(EditAnywhere, Category="Bubble", meta=(ClampMin="0", Units="m"))
	float RingHeight = 4.f;

	UPROPERTY(EditAnywhere, Category="Bubble", meta=(ClampMin="0", Units="m/s"))
	float RingSpeed = 70.f;

	UPROPERTY(EditAnywhere, Category="Bubble|Times", meta=(ClampMin="0.1", Units="s"))
	float WarningTime = 2.f;

	UPROPERTY(EditAnywhere, Category="Bubble|Times", meta=(ClampMin="0.1", Units="s"))
	float SwellTime = 2.f;

	UPROPERTY(EditAnywhere, Category="Bubble|Times", meta=(ClampMin="0.1", Units="s"))
	float RiseTime = 4.f;

	UPROPERTY(EditAnywhere, Category="Bubble|Times", meta=(ClampMin="0", Units="s"))
	float ShowTime = 6.f;

	UPROPERTY(EditAnywhere, Category="Bubble|Times", meta=(ClampMin="0.05", Units="s"))
	float PopTime = 0.5f;

	UPROPERTY(EditAnywhere, Category="Bubble|Times", meta=(ClampMin="0.1", Units="s"))
	float RingTime = 8.f;

private:
	void LaunchFromConsole(const TArray<FString>& Args);
	FVector2D FindOpenWater(const FVector2D& From, const FVector2D& Direction, double Distance) const;
	bool IsTouchingPlayer() const;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Skin;

	FOceanBubbleTimes Times;
	FOceanBubbleSize Size;
	FOceanSwell Swell;
	FVector2D Center = FVector2D::ZeroVector;
	double Age = 0.0;
	double PopAge = 0.0;
	double CenterHeight = 0.0;
	bool bActive = false;
	TUniquePtr<FAutoConsoleCommand> Command;
};
