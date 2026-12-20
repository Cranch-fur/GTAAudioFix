#include "AudioFix.h"






/* True once the game has written its audio manager instance and its initialised flag. */
bool AudioFix::IsInitialized()
{
	return audioManager != nullptr && audioManager[0] != 0;
}

uint8_t* AudioFix::GetEntityPointer(int id)
{
	return audioManager + layout->entityBaseOffset + (uint32_t)id * layout->entityStride;
}

int AudioFix::CountUsedEntities()
{
	int count = 0;
	uint8_t* entities = audioManager + layout->entityBaseOffset;
	for (int i = 0; i < layout->entityMax; i++)
	{
		if (entities[(uint32_t)i * layout->entityStride + 0x10] != 0)
			count++;
	}
	return count;
}

int AudioFix::CountEntitiesOfType(int type)
{
	int count = 0;
	uint8_t* entities = audioManager + layout->entityBaseOffset;
	for (int i = 0; i < layout->entityMax; i++)
	{
		uint8_t* entity = entities + (uint32_t)i * layout->entityStride;
		if (entity[0x10] != 0 && *(int32_t*)entity == type)
			count++;
	}
	return count;
}

int AudioFix::GetScriptPoolUsed()
{
	uint8_t** poolSlot = (uint8_t**)(gameBase + layout->scriptPoolPointerRva);
	uint8_t* pool = poolSlot != nullptr ? *poolSlot : nullptr;
	if (pool == nullptr)
		return -1;

	int size = *(int32_t*)(pool + 0x10);
	uint8_t* byteMap = *(uint8_t**)(pool + 8);
	if (byteMap == nullptr || size <= 0 || size > 4096)
		return -1;

	int used = 0;
	for (int i = 0; i < size; i++)
	{
		if ((int8_t)byteMap[i] >= 0)
			used++;
	}
	return used;
}

/* Pool layout: +0x00 objects, +0x08 slot byte map (negative = free), +0x10 capacity. */
bool AudioFix::GetScriptPool(uint8_t*& objects, uint8_t*& byteMap, int& size)
{
	uint8_t** poolSlot = (uint8_t**)(gameBase + layout->scriptPoolPointerRva);
	uint8_t* pool = poolSlot != nullptr ? *poolSlot : nullptr;
	if (pool == nullptr)
		return false;

	size = *(int32_t*)(pool + 0x10);
	objects = *(uint8_t**)(pool);
	byteMap = *(uint8_t**)(pool + 8);
	return objects != nullptr && byteMap != nullptr && size > 0 && size <= 4096;
}

void AudioFix::DeleteScriptObject(void* object)
{
	typedef void (*DeleteFunction)(void*);
	((DeleteFunction)(gameBase + layout->deleteScriptRva))(object);
}

void AudioFix::DestroyEntity(uint32_t id)
{
	typedef void (*DestroyFunction)(void*, uint32_t);
	((DestroyFunction)(gameBase + layout->destroyEntityRva))(audioManager, id);
}

/* Finds a free entity slot and fills it the same way the game's CreateLoopingScriptObject does. */
int AudioFix::CreateScriptEntity(void* object)
{
	uint8_t* entities = audioManager + layout->entityBaseOffset;
	int id = -1;
	for (int i = 0; i < layout->entityMax; i++)
	{
		if (entities[(uint32_t)i * layout->entityStride + 0x10] == 0)
		{
			id = i;
			break;
		}
	}

	if (id < 0)
		return -3;

	uint32_t count = *(uint32_t*)(audioManager + layout->entityCountOffset);
	if (count >= (uint32_t)layout->entityMax)
		return -3;

	uint8_t* entity = entities + (uint32_t)id * layout->entityStride;
	*(int32_t*)(entity + 0x00) = layout->scriptType;
	*(uint64_t*)(entity + 0x08) = (uint64_t)(uintptr_t)object;
	*(uint32_t*)(entity + 0x10) = 0x00000001u | ((uint32_t)layout->noSound << 16); // used=1, status=0, event0=SOUND_NO_SOUND.
	*(uint32_t*)(entity + 0x14) = (uint32_t)layout->noSound | ((uint32_t)layout->noSound << 16); // event1, event2.
	*(uint16_t*)(entity + 0x18) = layout->noSound; // event3.
	for (int k = 0; k < 4; k++)
		*(float*)(entity + 0x1C + k * 4) = 0.0f;
	entity[0x2C] = 0; // AudioEvents.

	*(uint32_t*)(audioManager + layout->entityOrderOffset + count * 4) = (uint32_t)id;
	*(uint32_t*)(audioManager + layout->entityCountOffset) = count + 1;
	entity[0x11] = 1; // m_bStatus = TRUE.
	return id;
}

bool AudioFix::ListContains(const uint32_t* list, int count, uint32_t id)
{
	for (int i = 0; i < count; i++)
	{
		if (list[i] == id)
			return true;
	}
	return false;
}

bool AudioFix::IsLoopingScriptSound(uint16_t sound)
{
	return GameLayout::IsLoopingScriptSound(*layout, sound);
}

bool AudioFix::BuiltinContains(uint32_t id)
{
	int total = *(int32_t*)(audioManager + layout->scriptTotalOffset);
	if (total < 0)
		total = 0;
	if (total > layout->scriptMax)
		total = layout->scriptMax;

	int32_t* indices = (int32_t*)(audioManager + layout->scriptIndexOffset);
	for (int i = 0; i < total; i++)
	{
		if ((uint32_t)indices[i] == id)
			return true;
	}
	return false;
}

void AudioFix::CleanupEntity(uint32_t id)
{
	if (id >= (uint32_t)layout->entityMax)
		return;

	uint8_t* entity = GetEntityPointer((int)id);
	if (entity[0x10] == 0)
		return;

	if (*(int32_t*)entity == layout->scriptType)
	{
		void* object = *(void**)(entity + 0x08);
		if (object != nullptr)
		{
			DeleteScriptObject(object);
			*(uint64_t*)(entity + 0x08) = 0;
		}
	}

	DestroyEntity(id);
}

bool AudioFix::IsEntityPending(uint32_t id)
{
	if (BuiltinContains(id))
		return true;
	if (ListContains(previousOverflowIds, previousOverflowCount, id))
		return true;
	if (ListContains(currentOverflowIds, currentOverflowCount, id))
		return true;
	return false;
}

bool AudioFix::EntityPointsToObject(int id, void* object)
{
	if (id < 0 || id >= layout->entityMax)
		return false;

	uint8_t* entity = GetEntityPointer(id);
	if (entity[0x10] == 0 || *(int32_t*)entity != layout->scriptType)
		return false;

	return *(void**)(entity + 0x08) == object;
}

/* Removes script entities that are neither looping sounds nor pending one-shot cleanup. */
void AudioFix::CleanupLeakedEntities(int& cleaned)
{
	uint8_t* entities = audioManager + layout->entityBaseOffset;
	for (int i = 0; i < layout->entityMax; i++)
	{
		uint8_t* entity = entities + (uint32_t)i * layout->entityStride;
		if (entity[0x10] == 0 || *(int32_t*)entity != layout->scriptType)
			continue;
		if (IsEntityPending((uint32_t)i))
			continue;

		void* object = *(void**)(entity + 0x08);
		if (object == nullptr)
		{
			CleanupEntity((uint32_t)i);
			cleaned++;
			continue;
		}

		uint16_t sound = *(uint16_t*)object;
		if (IsLoopingScriptSound(sound) == false)
		{
			CleanupEntity((uint32_t)i);
			cleaned++;
		}
	}
}

/*
	Leaked one-shot objects that never got an entity (e.g. loaded from a save when the entity pool was
	already full) are not visible in the entity scan above, so they are removed straight from the pool.
*/
void AudioFix::CleanupLeakedPoolObjects(int& cleaned)
{
	uint8_t* objects = nullptr;
	uint8_t* byteMap = nullptr;
	int size = 0;
	if (GetScriptPool(objects, byteMap, size) == false)
		return;

	for (int i = 0; i < size; i++)
	{
		if ((int8_t)byteMap[i] < 0) // Free slot.
			continue;

		uint8_t* object = objects + (uint32_t)i * 20;
		uint16_t sound = *(uint16_t*)object;
		if (IsLoopingScriptSound(sound))
			continue;

		int id = *(int32_t*)(object + 0x10);
		if (EntityPointsToObject(id, object))
		{
			if (IsEntityPending((uint32_t)id))
				continue; // Pending one-shot, keep.
			CleanupEntity((uint32_t)id); // Deletes object and entity.
		}
		else
			DeleteScriptObject(object); // Orphan pool object.

		cleaned++;
	}
}

/* Gives looping script objects their entity back if a loaded save had more objects than entities. */
void AudioFix::RestoreLoopingEntities(int& restored)
{
	uint8_t* objects = nullptr;
	uint8_t* byteMap = nullptr;
	int size = 0;
	if (GetScriptPool(objects, byteMap, size) == false)
		return;

	for (int i = 0; i < size; i++)
	{
		if ((int8_t)byteMap[i] < 0) // Free slot.
			continue;

		uint8_t* object = objects + (uint32_t)i * 20;
		uint16_t sound = *(uint16_t*)object;
		if (IsLoopingScriptSound(sound) == false)
			continue;

		int id = *(int32_t*)(object + 0x10);
		if (EntityPointsToObject(id, object))
			continue;

		int newId = CreateScriptEntity(object);
		*(int32_t*)(object + 0x10) = newId;
		if (newId >= 0)
			restored++;
	}
}

/*
	Called at the start of ServiceSoundEffects:
	- frees overflow one-shot script entities once they have been processed,
	- removes leaked one-shot script entities (and orphan pool objects in GTA III DE),
	- re-creates audio entities for looping script objects that lost theirs (loaded saves).
*/
void AudioFix::OnServiceEntry()
{
	if (audioManager == nullptr)
		return;

	for (int i = 0; i < previousOverflowCount; i++)
		CleanupEntity(previousOverflowIds[i]);
	previousOverflowCount = 0;

	if (currentOverflowCount > 0)
	{
		int count = currentOverflowCount;
		if (count > maxOverflow)
			count = maxOverflow;
		memcpy(previousOverflowIds, currentOverflowIds, (size_t)count * sizeof(uint32_t));
		previousOverflowCount = count;
		currentOverflowCount = 0;
	}

	if (IsInitialized() == false)
		return;

	int cleaned = 0;
	CleanupLeakedEntities(cleaned);

	/* GTA III DE saves can also contain leaked pool objects without an entity. */
	if (layout->cleansScriptPoolObjects)
		CleanupLeakedPoolObjects(cleaned);

	if (cleaned > 0)
	{
		Log::Write("cleaned %d leaked one-shot script entities; now used=%d type%d=%d scriptPool=%d",
			cleaned, CountUsedEntities(), layout->scriptType, CountEntitiesOfType(layout->scriptType), GetScriptPoolUsed());
	}

	int restored = 0;
	RestoreLoopingEntities(restored);
	if (restored > 0)
	{
		Log::Write("restored %d looping script entities; used=%d type%d=%d",
			restored, CountUsedEntities(), layout->scriptType, CountEntitiesOfType(layout->scriptType));
	}
}

/* Replacement for cAudioManager::CreateOneShotScriptObject(cAudioScriptObject* object). */
void AudioFix::HookCreateOneShotScriptObject(void* manager, void* object)
{
	if (audioManager == nullptr)
		audioManager = (uint8_t*)manager;
	if (IsInitialized() == false || object == nullptr)
		return;

	int id = CreateScriptEntity(object);
	if (id < 0)
	{
		DeleteScriptObject(object); // Don't leak the pool object when the entity pool is full.
		return;
	}

	uint8_t* entity = GetEntityPointer(id);
	uint16_t sound = *(uint16_t*)object;
	*(int16_t*)(entity + 0x12) = (int16_t)sound; // m_awAudioEvent[0].
	entity[0x2C] = 1; // m_AudioEvents = 1.

	int total = *(int32_t*)(audioManager + layout->scriptTotalOffset);
	if (total >= 0 && total < layout->scriptMax)
	{
		*(int32_t*)(audioManager + layout->scriptIndexOffset + (uint32_t)total * 4) = id;
		*(int32_t*)(audioManager + layout->scriptTotalOffset) = total + 1;
	}
	else
	{
		if (currentOverflowCount < maxOverflow)
			currentOverflowIds[currentOverflowCount++] = (uint32_t)id;
		else
		{
			// Absolute last resort: never leak.
			*(uint64_t*)(entity + 0x08) = 0;
			DeleteScriptObject(object);
			DestroyEntity((uint32_t)id);
		}
	}
}

/* Reserves executable memory close enough to target for a 32-bit relative jump. */
void* AudioFix::AllocateNear(void* target, size_t size)
{
	SYSTEM_INFO systemInfo = {};
	GetSystemInfo(&systemInfo);

	uintptr_t granularity = systemInfo.dwAllocationGranularity;
	uintptr_t targetAddress = (uintptr_t)target;
	uintptr_t baseAddress = targetAddress & ~(granularity - 1);
	const uintptr_t searchRange = 0x70000000ULL;

	for (uintptr_t offset = granularity; offset < searchRange; offset += granularity)
	{
		uintptr_t candidate = baseAddress + offset;
		void* memory = VirtualAlloc((void*)candidate, size, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
		if (memory != nullptr)
			return memory;

		if (baseAddress >= offset)
		{
			candidate = baseAddress - offset;
			memory = VirtualAlloc((void*)candidate, size, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
			if (memory != nullptr)
				return memory;
		}
	}

	return nullptr;
}

/* Writes a "mov rax, destination; jmp rax" thunk near the target and patches the target with a rel32 jump. */
bool AudioFix::PatchJump(void* target, void* destination)
{
	uint8_t* thunk = (uint8_t*)AllocateNear(target, 64);
	if (thunk == nullptr)
		return false;

	thunk[0] = 0x48;
	thunk[1] = 0xB8;
	*(uint64_t*)(thunk + 2) = (uint64_t)(uintptr_t)destination;
	thunk[10] = 0xFF;
	thunk[11] = 0xE0;
	FlushInstructionCache(GetCurrentProcess(), thunk, 16);

	DWORD oldProtection = 0;
	if (VirtualProtect(target, 5, PAGE_EXECUTE_READWRITE, &oldProtection) == FALSE)
		return false;

	uint8_t* targetBytes = (uint8_t*)target;
	targetBytes[0] = 0xE9;
	*(int32_t*)(targetBytes + 1) = (int32_t)((uintptr_t)thunk - ((uintptr_t)targetBytes + 5));
	FlushInstructionCache(GetCurrentProcess(), targetBytes, 5);
	VirtualProtect(target, 5, oldProtection, &oldProtection);
	return true;
}

/*
	Hooks the entry of ServiceSoundEffects. The overwritten instruction saves rbx to the stack and its
	displacement differs between the two games, so it's rebuilt from the layout before jumping back.
*/
bool AudioFix::InstallServiceHook()
{
	uint8_t* target = gameBase + layout->serviceRva;
	const uint8_t expected[5] = { 0x48, 0x89, 0x5C, 0x24, layout->serviceStackOffset };
	if (memcmp(target, expected, 5) != 0)
	{
		Log::Write("%s ServiceSoundEffects signature mismatch: %02X %02X %02X %02X %02X",
			layout->logPrefix, target[0], target[1], target[2], target[3], target[4]);
		return false;
	}

	uint8_t* thunk = (uint8_t*)AllocateNear(target, 64);
	if (thunk == nullptr)
	{
		Log::Write("%s AllocateNear failed for service hook", layout->logPrefix);
		return false;
	}

	int i = 0;
	thunk[i++] = 0x48; thunk[i++] = 0x83; thunk[i++] = 0xEC; thunk[i++] = 0x08; // sub rsp, 8.
	thunk[i++] = 0x48; thunk[i++] = 0xB8; // mov rax, OnServiceEntry.
	*(uint64_t*)(thunk + i) = (uint64_t)(uintptr_t)&AudioFix::OnServiceEntry; i += 8;
	thunk[i++] = 0xFF; thunk[i++] = 0xD0; // call rax.
	thunk[i++] = 0x48; thunk[i++] = 0x83; thunk[i++] = 0xC4; thunk[i++] = 0x08; // add rsp, 8.
	thunk[i++] = 0x48; thunk[i++] = 0x89; thunk[i++] = 0x5C; thunk[i++] = 0x24; thunk[i++] = layout->serviceStackOffset; // mov [rsp+offset], rbx.
	thunk[i++] = 0x48; thunk[i++] = 0xB8; // mov rax, return address.
	*(uint64_t*)(thunk + i) = (uint64_t)(uintptr_t)(gameBase + layout->serviceReturnRva); i += 8;
	thunk[i++] = 0xFF; thunk[i++] = 0xE0; // jmp rax.
	FlushInstructionCache(GetCurrentProcess(), thunk, (SIZE_T)i);

	DWORD oldProtection = 0;
	if (VirtualProtect(target, 5, PAGE_EXECUTE_READWRITE, &oldProtection) == FALSE)
		return false;

	target[0] = 0xE9;
	*(int32_t*)(target + 1) = (int32_t)((uintptr_t)thunk - ((uintptr_t)target + 5));
	FlushInstructionCache(GetCurrentProcess(), target, 5);
	VirtualProtect(target, 5, oldProtection, &oldProtection);
	return true;
}

bool AudioFix::InstallCreateHook()
{
	uint8_t* target = gameBase + layout->createOneShotRva;
	const uint8_t expected[5] = { 0x4C, 0x8B, 0xCA, 0x33, 0xD2 };
	if (memcmp(target, expected, 5) != 0)
	{
		Log::Write("%s CreateOneShotScriptObject signature mismatch: %02X %02X %02X %02X %02X",
			layout->logPrefix, target[0], target[1], target[2], target[3], target[4]);
		return false;
	}

	return PatchJump(target, (void*)&AudioFix::HookCreateOneShotScriptObject);
}

void AudioFix::InstallHooks()
{
	gameBase = (uint8_t*)GetModuleHandleW(nullptr);
	if (gameBase == nullptr)
		return;

	Log::Initialize(L"GTAAudioFix.log");

	layout = GameLayout::Detect();
	if (layout == nullptr)
	{
		Log::Write("GTAAudioFix: unsupported executable, proxy-only mode");
		return;
	}

	audioManager = gameBase + layout->audioManagerRva;
	bool serviceHookInstalled = InstallServiceHook();
	bool createHookInstalled = InstallCreateHook();

	Log::Write("GTAAudioFix loaded (%s): base=%p serviceHook=%d createHook=%d used=%d type%d=%d scriptPool=%d",
		layout->displayName, gameBase, serviceHookInstalled ? 1 : 0, createHookInstalled ? 1 : 0,
		CountUsedEntities(), layout->scriptType, CountEntitiesOfType(layout->scriptType), GetScriptPoolUsed());
}

/* Called from DllMain on process attach. */
void AudioFix::Initialize()
{
	InstallHooks();
}
