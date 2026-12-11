// Illuminated Core Framework: the way in for other mods - the plugin interface (IlluminatedCoreAPI.h) and the script functions
// (IlluminatedCore.psc), both one shim over the kernel (Api.cpp)
// Copyright (C) 2026 izzydoingit
// GPL-3.0-or-later; see the LICENSE file.

#pragma once

#include "Lifecycle.h"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Core::Api
{
	// SKSEPluginLoad, on the game's main thread: the thread every call is checked against, and the table opened for post-load
	void Open();
	// SKSEPluginLoad on a game this build is not for: the core stays idle, and every call is refused saying so
	void Idle();
	// whether any mod named itself: a moment the core would otherwise skip with no part awake is still told to it
	[[nodiscard]] bool Wanted();
	// post-post-load: a hook-time call (Register, OnMoment, OnLightMade) is too late from here on
	void Seal();
	// data load, before the moment is told: a light call is taken from here on
	void DataReady();
	// each moment of the session after the parts heard it: every plugin's callback, then the script event. Main thread
	void Heard(Lifecycle::Moment a_moment, bool a_ok);
	// SKSE's Papyrus interface asks for the script functions at load
	bool RegisterPapyrus(RE::BSScript::IVirtualMachine* a_vm);

	// what other mods put on a part's lights: the one kOutside voice for that part (1 = no say). Main thread
	[[nodiscard]] float OutsideShare(std::string_view a_part);

	// the mods that named themselves, for the Installed page: name, author and whether it was switched off at this start, in the
	// order they came. Any thread (the menu draws on the render thread; the list is copied under the lock)
	struct Caller
	{
		std::string name;
		std::string author;
		bool        off{ false };
	};
	[[nodiscard]] std::vector<Caller> Callers();
}

// the one export other plugins look for (IlluminatedCoreAPI.h kRequestExport): the table for the interface version a caller was
// built on, null for a version this core does not serve
extern "C" __declspec(dllexport) void* IlluminatedCore_RequestPluginAPI(std::uint32_t a_version) noexcept;
