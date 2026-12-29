#include "PlanetSettings.h"
#include "Misc/ConfigCacheIni.h"

const UPlanetSettings& UPlanetSettings::Reload()
{
	FString Filename;
	FConfigCacheIni::LoadGlobalIniFile(Filename, TEXT("Planet"), nullptr, true);
	UPlanetSettings* Settings = GetMutableDefault<UPlanetSettings>();
	Settings->ReloadConfig();
	Settings->VoxelSize = FMath::Clamp(Settings->VoxelSize, 1.f, 32.f);
	Settings->ApplyTimePerFrame = FMath::Max(Settings->ApplyTimePerFrame, 0.1f);
	return *Settings;
}
