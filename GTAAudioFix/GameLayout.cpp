#include "GameLayout.h"






/*
	Both executables were tested with version 1.0.113.49697469 (2024-11-13).
	The only intentional gameplay difference is the script pool cleanup: GTA III DE saves can contain
	leaked pool objects without an entity, while Vice City DE only needs the entity scan and restore.
*/
const GameLayout GameLayout::gta3Layout =
{
	.game = Game::Gta3,
	.executableName = L"LibertyCity.exe",
	.displayName = "GTA III - The Definitive Edition",
	.logPrefix = "GTA3AudioFix",
	.audioManagerRva = 0x514B350ULL,
	.createOneShotRva = 0xFEF770ULL,
	.serviceRva = 0xFEDD00ULL,
	.serviceReturnRva = 0xFEDD05ULL,
	.destroyEntityRva = 0xFED9B0ULL,
	.deleteScriptRva = 0xFEDCA0ULL,
	.scriptPoolPointerRva = 0x53D7478ULL,
	.entityBaseOffset = 0x2510,
	.entityStride = 0x30,
	.entityMax = 200,
	.entityOrderOffset = 0x4A90,
	.entityCountOffset = 0x4DB0,
	.scriptIndexOffset = 0x4DB4,
	.scriptTotalOffset = 0x4E54,
	.scriptMax = 40,
	.scriptType = 5,
	.noSound = 0xA7,
	.serviceStackOffset = 0x20,
	.cleansScriptPoolObjects = true,
};

const GameLayout GameLayout::viceCityLayout =
{
	.game = Game::ViceCity,
	.executableName = L"ViceCity.exe",
	.displayName = "GTA Vice City - The Definitive Edition",
	.logPrefix = "VCAudioFix",
	.audioManagerRva = 0x521EE40ULL,
	.createOneShotRva = 0x10068F0ULL,
	.serviceRva = 0x1004A90ULL,
	.serviceReturnRva = 0x1004A95ULL,
	.destroyEntityRva = 0x1004740ULL,
	.deleteScriptRva = 0x1004A30ULL,
	.scriptPoolPointerRva = 0x545DE18ULL,
	.entityBaseOffset = 0x2510,
	.entityStride = 0x30,
	.entityMax = 250,
	.entityOrderOffset = 0x53F0,
	.entityCountOffset = 0x57D8,
	.scriptIndexOffset = 0x585C,
	.scriptTotalOffset = 0x58FC,
	.scriptMax = 40,
	.scriptType = 4,
	.noSound = 0xCD,
	.serviceStackOffset = 0x18,
	.cleansScriptPoolObjects = false,
};



/* Returns nullptr if the current process isn't one of the supported game executables. */
const GameLayout* GameLayout::Detect()
{
	wchar_t executablePath[MAX_PATH] = {};
	DWORD length = GetModuleFileNameW(nullptr, executablePath, MAX_PATH);
	if (length == 0 || length >= MAX_PATH)
		return nullptr;

	std::wstring path(executablePath, length);
	size_t separator = path.find_last_of(L"\\/");
	std::wstring fileName = separator == std::wstring::npos ? path : path.substr(separator + 1);

	if (CompareStringOrdinal(fileName.c_str(), (int)fileName.size(), gta3Layout.executableName.c_str(), (int)gta3Layout.executableName.size(), TRUE) == CSTR_EQUAL)
		return &gta3Layout;

	if (CompareStringOrdinal(fileName.c_str(), (int)fileName.size(), viceCityLayout.executableName.c_str(), (int)viceCityLayout.executableName.size(), TRUE) == CSTR_EQUAL)
		return &viceCityLayout;

	return nullptr;
}

/*
	Script sound IDs that ProcessLoopingScriptObject handles (ambient loops).
	Any other ID on a script entity that is not pending one-shot cleanup is a leaked one-shot object.
*/
bool GameLayout::IsLoopingScriptSound(const GameLayout& gameLayout, uint16_t sound)
{
	if (gameLayout.game == Game::Gta3)
	{
		if (sound <= 77)
			return true;
		if (sound >= 84 && sound <= 91) // RAVE_1..3_LOOP_S/L, MISTY_SEX_S/L.
			return true;
		if (sound == 102) // PRETEND_FIRE_LOOP.
			return true;
		return false;
	}

	/* Vice City DE. */
	if (sound == 0 || sound == 2 || sound == 4 || sound == 6 || sound == 11 || sound == 51)
		return true;
	if (sound >= 21 && sound <= 34) // Legacy BUILDING_* loops.
		return true;
	if (sound >= 36 && sound <= 46) // NEW_BUILDING_* loops.
		return true;
	return false;
}
