#pragma once

#include "CoreMinimal.h"

struct FOceanSwell
{
	FVector2D Center = FVector2D::ZeroVector;
	double DomeHeight = 0.0;
	double DomeRadius = 1.0;
	double RingHeight = 0.0;
	double RingRadius = 0.0;
	double RingWidth = 1.0;

	double GetHeight(const FVector2D& Position) const;
};

struct FOceanBubbleTimes
{
	double Warning = 2.0;
	double Swell = 2.0;
	double Rise = 4.0;
	double Show = 6.0;
	double Pop = 0.5;
	double Ring = 8.0;

	double GetPopAge() const { return Warning + Swell + Rise + Show; }
};

struct FOceanBubbleSize
{
	double Radius = 100.0;
	double FlyHeight = 250.0;
	double RingHeight = 4.0;
	double RingSpeed = 70.0;
};

struct FOceanBubbleState
{
	double Height = 0.0;
	double Shape = 0.0;
	double Pop = 0.0;
	bool bVisible = false;
	bool bFinished = false;
	FOceanSwell Swell;

	static FOceanBubbleState Get(const FOceanBubbleTimes& Times, const FOceanBubbleSize& Size, double Age, double PopAge);
};
