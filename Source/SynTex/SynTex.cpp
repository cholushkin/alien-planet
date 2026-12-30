#include "SynTex.h"
#include "SynTexWfc.h"
#include "Engine/Texture2D.h"
#include "ImageCore.h"

void FSynTexSettings::LoadPattern()
{
#if WITH_EDITOR
	Pattern = FSynTexField();
	FImage Image;
	if (!Texture || !Texture->Source.GetMipImage(Image, 0))
	{
		return;
	}
	Image.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
	Pattern.Width = Image.SizeX;
	Pattern.Height = Image.SizeY;
	Pattern.Values.Reserve(Pattern.Width * Pattern.Height);
	for (const FColor& Pixel : Image.AsBGRA8())
	{
		Pattern.Values.Add(float((Pixel.R + Pixel.G + Pixel.B) / (3.0 * 255.0)));
	}
#endif
}

FSynTexField SynTex::Generate(const FSynTexSettings& Settings)
{
	FSynTexField Field;
	switch (Settings.Algorithm)
	{
	case ESynTexAlgorithm::WaveFunctionCollapse:
		Field = SynTexWfc::Generate(Settings.Pattern, FMath::Clamp(Settings.ImageSize, 8, 256), FMath::Max(Settings.TileSize, 2), Settings.Seed);
		break;
	}

	if (Settings.bMask)
	{
		const double Radius = Field.Width * Settings.MaskRadius;
		const double Softness = FMath::Max(Radius * Settings.MaskSoftness, UE_DOUBLE_SMALL_NUMBER);
		const FVector2D Center(Field.Width / 2.0, Field.Height / 2.0);
		for (int32 Index = 0; Index < Field.Values.Num(); ++Index)
		{
			const double Distance = FVector2D::Distance(FVector2D(Index % Field.Width, Index / Field.Width), Center);
			Field.Values[Index] = FMath::Lerp(Field.Values[Index], 1.f, float(FMath::SmoothStep(Radius - Softness, Radius, Distance)));
		}
	}
	return Field;
}
