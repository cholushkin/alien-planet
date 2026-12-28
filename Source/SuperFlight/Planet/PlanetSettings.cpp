#include "PlanetSettings.h"
#include "Misc/ConfigCacheIni.h"

namespace PlanetDebug
{
	TAutoConsoleVariable<bool> Info(TEXT("SuperFlight.Debug.Info"), true, TEXT("Text with position, speed and chunk counts."));
	TAutoConsoleVariable<bool> Map(TEXT("SuperFlight.Debug.Map"), true, TEXT("Planet map. Also M on the keyboard and Start on the gamepad."));
	TAutoConsoleVariable<bool> Chunks(TEXT("SuperFlight.Debug.Chunks"), false, TEXT("Boxes around visible chunks, colored by detail level."));
	TAutoConsoleVariable<bool> ChunkLabels(TEXT("SuperFlight.Debug.ChunkLabels"), false, TEXT("Detail level and triangle count on visible chunks."));
	TAutoConsoleVariable<int32> ChunkLevel(TEXT("SuperFlight.Debug.ChunkLevel"), -1, TEXT("Show only this detail level, 0 to 5. -1 shows all."));
	TAutoConsoleVariable<float> ChunkDistance(TEXT("SuperFlight.Debug.ChunkDistance"), 1000.f, TEXT("How far chunk boxes and labels are drawn, in meters."));
	TAutoConsoleVariable<bool> Collision(TEXT("SuperFlight.Debug.Collision"), false, TEXT("Boxes around chunks that have collision."));
	TAutoConsoleVariable<bool> Hexagons(TEXT("SuperFlight.Debug.Hexagons"), false, TEXT("Borders and numbers of nearby hexagons."));
	TAutoConsoleVariable<bool> PlanetEdges(TEXT("SuperFlight.Debug.PlanetEdges"), false, TEXT("Walls where the planet wraps around."));
	TAutoConsoleVariable<bool> Ocean(TEXT("SuperFlight.Debug.Ocean"), false, TEXT("Mood spheres and values, and points on the water height that gameplay uses. The points must sit on the surface."));
	TAutoConsoleVariable<bool> FreezeStreaming(TEXT("SuperFlight.Debug.FreezeStreaming"), false, TEXT("Stop loading and unloading, to look at the detail levels from outside."));
}

const UPlanetSettings& UPlanetSettings::Reload()
{
	FString Filename;
	FConfigCacheIni::LoadGlobalIniFile(Filename, TEXT("Planet"), nullptr, true);
	UPlanetSettings* Settings = GetMutableDefault<UPlanetSettings>();
	Settings->ReloadConfig();
	return *Settings;
}

void UPlanetSettings::ApplyDebugDefaults() const
{
	PlanetDebug::Info->Set(bInfo, ECVF_SetByConsole);
	PlanetDebug::Map->Set(bMap, ECVF_SetByConsole);
	PlanetDebug::Chunks->Set(bChunks, ECVF_SetByConsole);
	PlanetDebug::ChunkLabels->Set(bChunkLabels, ECVF_SetByConsole);
	PlanetDebug::ChunkLevel->Set(ChunkLevel, ECVF_SetByConsole);
	PlanetDebug::ChunkDistance->Set(ChunkDistance, ECVF_SetByConsole);
	PlanetDebug::Collision->Set(bCollision, ECVF_SetByConsole);
	PlanetDebug::Hexagons->Set(bHexagons, ECVF_SetByConsole);
	PlanetDebug::PlanetEdges->Set(bPlanetEdges, ECVF_SetByConsole);
	PlanetDebug::Ocean->Set(false, ECVF_SetByConsole);
	PlanetDebug::FreezeStreaming->Set(false, ECVF_SetByConsole);
}

static FAutoConsoleCommand ResetDebugCommand(
	TEXT("SuperFlight.Debug.Reset"),
	TEXT("Read Config/DefaultPlanet.ini again and use its debug options."),
	FConsoleCommandDelegate::CreateLambda([] { UPlanetSettings::Reload().ApplyDebugDefaults(); }));
