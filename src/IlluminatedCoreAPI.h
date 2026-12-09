// IlluminatedCoreAPI.h - the programming interface of Illuminated Core Framework for other SKSE plugins.
//
// MIT License
//
// Copyright (c) 2026 izzydoingit
//
// Permission is hereby granted, free of charge, to any person obtaining a copy of this file (the "Software"), to deal in the
// Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute,
// sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to
// the following conditions:
//
// The above copyright notice and this permission notice shall be included in all copies or substantial portions of the
// Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE
// WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
// COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE,
// ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
//
// How to use it:
//   1. Copy this one file into the plugin. Nothing else of the core is needed to build.
//   2. At SKSE's kPostLoad message (not later), call IlluminatedCore::RequestAPI(). A null answer means the core is not
//      installed, is too old for this header, or an older mod's Illuminated.dll is in its place; the plugin then runs without it.
//   3. Call Register() once with the plugin's own name, and keep the handle it gives.
//
// The rules every call keeps:
//   - Main thread only. A call from any other thread is refused with kWrongThread and one line in the core's log. The three
//     reads under "what is there" (CoreVersion, LightingFound, IsPartAwake) change nothing and answer on any thread.
//   - Plain C across the line: every string handed in is copied before the call returns; every string handed out belongs to
//     the core and lives for the whole game session. Nothing is freed on the other side from where it was made.
//   - No exception crosses the line in either direction. Every function is noexcept; a callback of the plugin that throws is
//     caught, named once in the core's log, and not called again this session.
//   - The table starts with its version and size: a newer core adds functions at the end only, so a plugin built on an older
//     header keeps working. A function this header names but an older core lacks lies past that core's table: check it with
//     Reaches() (below) before reading it.
//   - A callback is not caught when it faults in hardware (a bad pointer): that ends the game, like a fault anywhere else.

#pragma once

#include <cstddef>
#include <cstdint>

#ifdef _WIN32
#	ifndef WIN32_LEAN_AND_MEAN
#		define WIN32_LEAN_AND_MEAN
#	endif
#	ifndef NOMINMAX
#		define NOMINMAX
#	endif
#	include <Windows.h>
#endif

namespace IlluminatedCore
{
	// the interface's version: 1 is this header. The core answers every version it still serves; a version above its own gets null
	inline constexpr std::uint32_t kInterfaceVersion = 1;
	// the core's file and the function it exports
	inline constexpr const char* kCoreFile = "Illuminated.dll";
	inline constexpr const char* kRequestExport = "IlluminatedCore_RequestPluginAPI";

	enum class APIResult : std::uint32_t
	{
		kOK = 0,
		// the call came from a thread other than the game's main thread
		kWrongThread,
		// the handle is not one Register gave
		kBadHandle,
		// a number or text the call cannot use (a broken number, an empty name, a key list that fails its check); nothing changed
		kBadValue,
		// the thing named does not exist (no such pulse, no such node on that reference, no such light)
		kNotFound,
		// the call came at a moment it may not (any call from a plugin's own SKSEPluginLoad, before the core's load ran; a hook-time
		// call after post-load; a light before the game's data has loaded), or the core is idle because its build is not for this game
		kWrongMoment,
		// the feature exists in this header but this core does not do it yet
		kNotYet,
		// the player switched this plugin off on the core's Installed page (from the game start that read it): Register still gives
		// the handle with this answer, and every call after it is refused the same way
		kSwitchedOff,
		// the core is stopping this call for its own fault; its log names it
		kFailed,
	};

	// the lighting the game draws with, read once at data load
	enum class Lighting : std::uint8_t
	{
		kCommunityShaders = 0,
		kENB = 1,
		kVanilla = 2,
	};

	// the moments of a game session a plugin can hear, in the order they come
	enum class Moment : std::uint8_t
	{
		kDataLoad = 1,         // the game's records are loaded (the core's own turn)
		kAfterAllPlugins = 2,  // one main-thread task later, every plugin's own data-load work done
		kPreLoadGame = 3,      // a save is about to load: let go of every light, reference and 3D kept
		kNewGame = 4,          // a new game starts: the same
		kPostLoadGame = 5,     // a save has loaded; the flag says whether it loaded well
		kLightsDropped = 6,    // the engine took the lights out of the scene (a cell change): hang lights again. Not sent by this
							   // core yet: it comes with the light calls (MakeLight answers kNotYet until then)
	};

	// the pulse shapes the core plays on a light, by number; the names the data files and scripts use are in the comment
	enum class Pulse : std::uint8_t
	{
		kNone = 0,           // "none"
		kFire = 1,           // "fire" (a 12 second loop of noise)
		kFrost = 2,          // "frost" (a 12 second loop of noise)
		kShock = 3,          // "shock" (a 12 second loop of noise)
		kHealing = 4,        // "healing"
		kAbsorbHealth = 5,   // "absorbhealth"
		kAbsorbMagicka = 6,  // "absorbmagicka"
		kAbsorbStamina = 7,  // "absorbstamina"
		kPoison = 8,         // "poison" (a 12 second loop of noise)
		kIllusion = 9,       // "illusion"
		kConjuration = 10,   // "conjuration"
		kAlteration = 11,    // "alteration"
		kMagelight = 12,     // "magelight"
		kWard = 13,          // "ward"
		kRune = 14,          // "rune"
	};

	// one key of a caller's own pulse: seconds into the loop, and the factor on the light's steady fade there
	struct PulseKey
	{
		float time;
		float value;
	};

	// a plugin's handle: given by Register, kept for the session
	using Handle = std::uint32_t;
	inline constexpr Handle kNoHandle = 0;

	// a light the core made for a caller; stays valid until it is let go or the session moves on (kPreLoadGame / kNewGame)
	using LightID = std::uint32_t;
	inline constexpr LightID kNoLight = 0;

	// the callbacks: plain functions, a_user is the pointer the plugin handed in with them
	using MomentCallback = void (*)(Moment a_moment, bool a_ok, void* a_user);
	// a light the core made (for any mod running on it) was hung in the scene: the reference's form id, the node's name and the
	// light's own pointer (a RE::NiPointLight*, valid only inside this call)
	using LightMadeCallback = void (*)(std::uint32_t a_refFormID, const char* a_node, void* a_niLight, void* a_user);

	struct IVIlluminatedCore1
	{
		// always first: the interface's version and the size of this table as the core built it
		std::uint32_t version;
		std::uint32_t size;

		// ---- what is there
		// the core's own version as one number: major * 1,000,000 + minor * 1,000 + patch (1.0.0 is 1000000)
		std::uint32_t (*CoreVersion)() noexcept;
		// the lighting found at data load; kVanilla before it was read
		Lighting (*LightingFound)() noexcept;
		// whether a part of the core runs this session ("illuminated", "relight", "creatures", ...: the Installed page's names)
		bool (*IsPartAwake)(const char* a_part) noexcept;

		// ---- who is calling
		// a plugin names itself once (its DLL name without .dll, at most 63 plain characters, no space at either end); the same name
		// again, in any case, gives the same handle,
		// and a name another author's mod already took is refused (kBadValue). The name is the line the player sees on the core's
		// Installed page with its own switch; switched off there, the answer is kSwitchedOff (the handle is still given). The author's
		// name follows the same rule; one that breaks it is left out (the log says so) and the mod counts as having no author
		APIResult (*Register)(const char* a_pluginName, const char* a_author, Handle* a_out) noexcept;

		// ---- a share of a light's brightness
		// a factor this plugin puts on every light of a core part (0 = dark, 1 = no say, at most 16). Several plugins' shares
		// multiply into the core's "outside" voice, held to 16 in all. a_part null = every part. No part reads that voice yet:
		// a share is kept and changes no light until one does
		APIResult (*SetShare)(Handle a_handle, const char* a_part, float a_share) noexcept;
		// the share back to no say (1)
		APIResult (*ClearShare)(Handle a_handle, const char* a_part) noexcept;

		// ---- lights of the plugin's own, made by the core
		// a point light hung on a node of a loaded reference: color 0-255 each, radius in game units, fade as the game's own.
		// The core puts it back by itself after the engine drops the scene's lights, and lets it go when the reference unloads
		APIResult (*MakeLight)(Handle a_handle, std::uint32_t a_refFormID, const char* a_node, std::uint8_t a_red,
			std::uint8_t a_green, std::uint8_t a_blue, float a_radius, float a_fade, LightID* a_out) noexcept;
		APIResult (*ReleaseLight)(Handle a_handle, LightID a_light) noexcept;
		// a pulse shape from the list on one of the plugin's own lights, at a depth of 0 to 2 (0 = steady)
		APIResult (*SetPulse)(Handle a_handle, LightID a_light, Pulse a_pulse, float a_depth) noexcept;
		// the same by the shape's name ("fire", "ward", ...)
		APIResult (*SetPulseByName)(Handle a_handle, LightID a_light, const char* a_name, float a_depth) noexcept;
		// the plugin's own loop of keys: the first at 0, the last at the loop's length with the first one's value, times rising,
		// values 0 to 16; judged whole - one bad key refuses the whole loop. Played on the game's own dimmer, no work per frame
		APIResult (*SetPulseKeys)(Handle a_handle, LightID a_light, const PulseKey* a_keys, std::uint32_t a_count) noexcept;

		// ---- hearing the core
		APIResult (*OnMoment)(Handle a_handle, MomentCallback a_callback, void* a_user) noexcept;
		// taken now, called once the light calls are in (no light is made before then)
		APIResult (*OnLightMade)(Handle a_handle, LightMadeCallback a_callback, void* a_user) noexcept;
	};

	using RequestPluginAPIFn = void* (*)(std::uint32_t a_version) noexcept;

	// at kPostLoad: the table, or null when the core is not there or does not serve this header's version
	[[nodiscard]] inline const IVIlluminatedCore1* RequestAPI() noexcept
	{
#ifdef _WIN32
		HMODULE core = ::GetModuleHandleA(kCoreFile);
		if (!core) {
			return nullptr;
		}
		auto* request = reinterpret_cast<RequestPluginAPIFn>(::GetProcAddress(core, kRequestExport));
		if (!request) {
			return nullptr;
		}
		auto* api = static_cast<const IVIlluminatedCore1*>(request(kInterfaceVersion));
		if (!api || api->version < kInterfaceVersion || api->size < sizeof(std::uint32_t) * 2) {
			return nullptr;
		}
		return api;
#else
		return nullptr;
#endif
	}

	// whether the table of the core that answered reaches a function (a newer header against an older core):
	// Reaches(api, offsetof(IlluminatedCore::IVIlluminatedCore1, SetPulseKeys)); a function past its size is not called
	[[nodiscard]] inline bool Reaches(const IVIlluminatedCore1* a_api, std::size_t a_offset) noexcept
	{
		return a_api && a_offset + sizeof(void*) <= a_api->size;
	}
}
