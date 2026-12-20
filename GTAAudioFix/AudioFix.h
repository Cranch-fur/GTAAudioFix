#pragma once
#include <cstdint>
#include <cstring>

#include <Windows.h>

#include "GameLayout.h"
#include "Log.h"






/*
	Universal script sound leak fix for GTA III DE and Vice City DE.

	The game keeps one-shot script sounds in a 40-entry list. When more than 40 are created in a frame,
	the extra cAudioScriptObject and its SCRIPTOBJECT audio entity stay allocated forever and are saved
	into the save file. This replaces CreateOneShotScriptObject with a version that stores the overflow
	in its own list and frees it on the next ServiceSoundEffects call, and cleans up already leaked
	objects on every ServiceSoundEffects call.
*/
class AudioFix
{
private:
	static constexpr int maxOverflow = 2048;

	static inline const GameLayout* layout = nullptr;
	static inline uint8_t* gameBase = nullptr;
	static inline uint8_t* audioManager = nullptr;

	static inline uint32_t previousOverflowIds[maxOverflow] = {};
	static inline int previousOverflowCount = 0;
	static inline uint32_t currentOverflowIds[maxOverflow] = {};
	static inline int currentOverflowCount = 0;

	static bool IsInitialized();
	static uint8_t* GetEntityPointer(int id);
	static int CountUsedEntities();
	static int CountEntitiesOfType(int type);
	static int GetScriptPoolUsed();

	static bool GetScriptPool(uint8_t*& objects, uint8_t*& byteMap, int& size);

	static void DeleteScriptObject(void* object);
	static void DestroyEntity(uint32_t id);
	static int CreateScriptEntity(void* object);

	static bool ListContains(const uint32_t* list, int count, uint32_t id);
	static bool IsLoopingScriptSound(uint16_t sound);
	static bool BuiltinContains(uint32_t id);
	static void CleanupEntity(uint32_t id);
	static bool IsEntityPending(uint32_t id);
	static bool EntityPointsToObject(int id, void* object);

	static void CleanupLeakedEntities(int& cleaned);
	static void CleanupLeakedPoolObjects(int& cleaned);
	static void RestoreLoopingEntities(int& restored);

	static void OnServiceEntry();
	static void HookCreateOneShotScriptObject(void* manager, void* object);

	static void* AllocateNear(void* target, size_t size);
	static bool PatchJump(void* target, void* destination);
	static bool InstallServiceHook();
	static bool InstallCreateHook();
	static void InstallHooks();


public:
	static void Initialize();
};
