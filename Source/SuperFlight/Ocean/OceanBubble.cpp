#include "OceanBubble.h"

namespace
{
	constexpr double DomeShare = 0.6;
	constexpr double DomeWidth = 2.0;
	constexpr double DomeFallTime = 2.0;
	constexpr double RingWidth = 40.0;
	constexpr double RingRiseTime = 0.5;

	double Bump(double Square)
	{
		const double Rest = FMath::Max(0.0, 1.0 - Square);
		return Rest * Rest;
	}
}

double FOceanSwell::GetHeight(const FVector2D& Position) const
{
	const double Distance = FVector2D::Distance(Position, Center);
	return DomeHeight * Bump(FMath::Square(Distance / DomeRadius)) + RingHeight * Bump(FMath::Square((Distance - RingRadius) / RingWidth));
}

FOceanBubbleState FOceanBubbleState::Get(const FOceanBubbleTimes& Times, const FOceanBubbleSize& Size, double Age, double PopAge)
{
	const double SwellEnd = Times.Warning + Times.Swell;
	const double RiseEnd = SwellEnd + Times.Rise;
	const double Moving = FMath::Min(Age, PopAge);
	const double Swelling = FMath::SmoothStep(Times.Warning, SwellEnd, Moving);
	const double Rising = FMath::SmoothStep(SwellEnd, RiseEnd, Moving);
	const double Falling = FMath::SmoothStep(SwellEnd, SwellEnd + DomeFallTime, Age);
	const double AfterPop = Age - PopAge;

	FOceanBubbleState State;
	const double Hidden = -1.2 * Size.Radius;
	const double UnderDome = (DomeShare - 1.0) * Size.Radius;
	State.Height = FMath::Lerp(FMath::Lerp(Hidden, UnderDome, Swelling), Size.FlyHeight, Rising);
	State.Shape = FMath::SmoothStep(SwellEnd + 0.5 * Times.Rise, RiseEnd + 0.25 * Times.Show, Moving);
	State.Pop = FMath::Clamp(AfterPop / FMath::Max(Times.Pop, 0.01), 0.0, 1.0);
	State.bVisible = Moving > Times.Warning && State.Pop < 1.0;
	State.bFinished = AfterPop > FMath::Max(Times.Pop, Times.Ring) && Age > SwellEnd + DomeFallTime;

	State.Swell.DomeHeight = DomeShare * Size.Radius * FMath::SmoothStep(Times.Warning, SwellEnd, Age) * (1.0 - Falling);
	State.Swell.DomeRadius = DomeWidth * Size.Radius;
	State.Swell.RingWidth = RingWidth;
	if (AfterPop > 0.0)
	{
		State.Swell.RingRadius = AfterPop * Size.RingSpeed;
		State.Swell.RingHeight = Size.RingHeight * FMath::SmoothStep(0.0, RingRiseTime, AfterPop) * FMath::Square(FMath::Max(0.0, 1.0 - AfterPop / FMath::Max(Times.Ring, 0.1)));
	}
	return State;
}
