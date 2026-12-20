#pragma once
#include <cstdint>
#include <string>

#include <Windows.h>






/*
	Layout of one supported game build and the values that differ between GTA III DE and Vice City DE.
	All offsets are relative to the game module base, the technical details are in FOR_AI_AGENTS.md
	of the original GTA3AudioFix_III_DE and VCAudioFix_VC_DE packages.
*/
class GameLayout
{
public:
	enum class Game
	{
		Gta3,
		ViceCity
	};

	Game game;
	std::wstring executableName;
	const char* displayName;
	const char* logPrefix;

	uintptr_t audioManagerRva;
	uintptr_t createOneShotRva;
	uintptr_t serviceRva;
	uintptr_t serviceReturnRva;
	uintptr_t destroyEntityRva;
	uintptr_t deleteScriptRva;
	uintptr_t scriptPoolPointerRva;

	uintptr_t entityBaseOffset;
	uint32_t entityStride;
	int entityMax;
	uintptr_t entityOrderOffset;
	uintptr_t entityCountOffset;
	uintptr_t scriptIndexOffset;
	uintptr_t scriptTotalOffset;
	int scriptMax;

	int scriptType;
	uint16_t noSound;
	uint8_t serviceStackOffset;
	bool cleansScriptPoolObjects;

	static const GameLayout* Detect();
	static bool IsLoopingScriptSound(const GameLayout& gameLayout, uint16_t sound);

private:
	static const GameLayout gta3Layout;
	static const GameLayout viceCityLayout;
};
