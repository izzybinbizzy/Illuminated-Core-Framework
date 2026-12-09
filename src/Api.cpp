// Illuminated Core Framework: the way in for other mods - the plugin interface's table (IlluminatedCoreAPI.h), its export, and
// the script functions (IlluminatedCore.psc). One shim over the kernel: every call is judged by ApiRules.h first, refused whole
// with a reason, and only then handed on. No exception leaves a function here, and none from a caller's callback enters the game
// Copyright (C) 2026 izzydoingit
// GPL-3.0-or-later; see the LICENSE file.

#include "Api.h"

#include "ApiRules.h"
#include "IlluminatedCoreAPI.h"
#include "Kernel.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <format>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Core::Api
{
	// the header other authors build on is a contract: every number it publishes is the kernel's own number, read across by a
	// plain cast below. Each is held here, so a pulse shape, moment or version added or moved on one side only stops the build
	// instead of changing what a plugin built on an older header asks for (the lighting's numbers: Lighting.cpp)
	static_assert(IlluminatedCore::kInterfaceVersion == ApiRules::kInterfaceVersion);
	static_assert(static_cast<std::size_t>(IlluminatedCore::Pulse::kRune) + 1 == Pulse::kNames.size());
	static_assert(static_cast<int>(IlluminatedCore::Pulse::kNone) == static_cast<int>(Pulse::Kind::kNone) &&
				  static_cast<int>(IlluminatedCore::Pulse::kFire) == static_cast<int>(Pulse::Kind::kFire) &&
				  static_cast<int>(IlluminatedCore::Pulse::kFrost) == static_cast<int>(Pulse::Kind::kFrost) &&
				  static_cast<int>(IlluminatedCore::Pulse::kShock) == static_cast<int>(Pulse::Kind::kShock) &&
				  static_cast<int>(IlluminatedCore::Pulse::kHealing) == static_cast<int>(Pulse::Kind::kHealing) &&
				  static_cast<int>(IlluminatedCore::Pulse::kAbsorbHealth) == static_cast<int>(Pulse::Kind::kAbsorbHealth) &&
				  static_cast<int>(IlluminatedCore::Pulse::kAbsorbMagicka) == static_cast<int>(Pulse::Kind::kAbsorbMagicka) &&
				  static_cast<int>(IlluminatedCore::Pulse::kAbsorbStamina) == static_cast<int>(Pulse::Kind::kAbsorbStamina) &&
				  static_cast<int>(IlluminatedCore::Pulse::kPoison) == static_cast<int>(Pulse::Kind::kPoison) &&
				  static_cast<int>(IlluminatedCore::Pulse::kIllusion) == static_cast<int>(Pulse::Kind::kIllusion) &&
				  static_cast<int>(IlluminatedCore::Pulse::kConjuration) == static_cast<int>(Pulse::Kind::kConjuration) &&
				  static_cast<int>(IlluminatedCore::Pulse::kAlteration) == static_cast<int>(Pulse::Kind::kAlteration) &&
				  static_cast<int>(IlluminatedCore::Pulse::kMagelight) == static_cast<int>(Pulse::Kind::kMagelight) &&
				  static_cast<int>(IlluminatedCore::Pulse::kWard) == static_cast<int>(Pulse::Kind::kWard) &&
				  static_cast<int>(IlluminatedCore::Pulse::kRune) == static_cast<int>(Pulse::Kind::kRune));
	static_assert(static_cast<int>(IlluminatedCore::Moment::kDataLoad) == static_cast<int>(Lifecycle::Moment::kDataLoad) &&
				  static_cast<int>(IlluminatedCore::Moment::kAfterAllPlugins) == static_cast<int>(Lifecycle::Moment::kAfterAllPlugins) &&
				  static_cast<int>(IlluminatedCore::Moment::kPreLoadGame) == static_cast<int>(Lifecycle::Moment::kPreLoadGame) &&
				  static_cast<int>(IlluminatedCore::Moment::kNewGame) == static_cast<int>(Lifecycle::Moment::kNewGame) &&
				  static_cast<int>(IlluminatedCore::Moment::kPostLoadGame) == static_cast<int>(Lifecycle::Moment::kPostLoadGame) &&
				  static_cast<int>(IlluminatedCore::Moment::kLightsDropped) == static_cast<int>(Lifecycle::Moment::kLightsDropped) &&
				  static_cast<std::size_t>(IlluminatedCore::Moment::kLightsDropped) + 1 == Lifecycle::kMoments);

	namespace
	{
		using ApiRules::Stage;
		using ApiRules::Verdict;
		using IlluminatedCore::APIResult;

		struct Listener
		{
			IlluminatedCore::MomentCallback    moment{ nullptr };
			IlluminatedCore::LightMadeCallback made{ nullptr };
			void*                              user{ nullptr };
			// a callback that threw is not called again this session
			bool spent{ false };
		};

		struct Entry
		{
			std::string name;
			std::string author;
			// why its last call was refused ("" when it was not)
			std::string problem;
			// its share per part ("" = every part); a part with no line is 1
			std::vector<std::pair<std::string, float>> shares;
			std::vector<Listener>                      listeners;
			// the player switched it off on the Installed page (as Settings.ini read at this start): every call after Register is
			// refused with kSwitchedOff
			bool off{ false };
		};

		// the one reason a switched-off mod is given, at Register and at every call after
		constexpr std::string_view kOffWhy = "switched off on the Installed page";

		std::atomic<Stage> gStage{ Stage::kLoading };
		// the game's main thread, taken at SKSEPluginLoad (Open), which SKSE calls on it; 0 before then
		std::atomic<std::uint32_t> gMainThread{ 0 };
		// the wrong game: the core's load stopped before Open, and no call is ever taken
		std::atomic<bool> gIdle{ false };
		// every caller's state: changed and read on the main thread (each function checks first); the lock keeps a reader on
		// another thread (the menu's draw) from a half-written list
		std::mutex         gLock;
		std::vector<Entry> gCallers;

		// whether a call may go on from where it came: a refusal's answer, or none. SKSE loads every plugin's file before it calls
		// any plugin's load, so another plugin's own SKSEPluginLoad can reach the table before the core's load ran: that is the
		// wrong moment (kPostLoad is where the header says to call), not the wrong thread. The core's log is not open then; the
		// answer alone tells the caller
		[[nodiscard]] std::optional<APIResult> NotHere(std::string_view a_call)
		{
			if (gIdle.load()) {
				SKSE::log::warn(
					"{} refused: this build of Illuminated Core Framework is not for this game, so it stays idle (its box "
					"names the build to install)",
					a_call);
				return APIResult::kWrongMoment;
			}
			const auto thread = gMainThread.load();
			if (thread == 0) {
				SKSE::log::warn("{} refused: {} - the core's own load has not run (call at SKSE's post-load message)", a_call,
					ApiRules::Why(Verdict::kTooEarly));
				return APIResult::kWrongMoment;
			}
			if (REX::W32::GetCurrentThreadId() != thread) {
				SKSE::log::warn("{} refused: called off the game's main thread", a_call);
				return APIResult::kWrongThread;
			}
			return std::nullopt;
		}

		// the handle is the caller's place in the list plus one, so 0 is never a handle
		[[nodiscard]] Entry* Find(IlluminatedCore::Handle a_handle)
		{
			return a_handle != IlluminatedCore::kNoHandle && a_handle <= gCallers.size() ? &gCallers[a_handle - 1] : nullptr;
		}

		// by name in any case, as its switch in Settings.ini is found
		[[nodiscard]] Entry* FindByName(std::string_view a_name)
		{
			for (auto& caller : gCallers) {
				if (SwitchesText::Same(caller.name, a_name)) {
					return &caller;
				}
			}
			return nullptr;
		}

		// a refusal: the caller's reason kept for LastProblem, one log line, the result handed back
		APIResult Refuse(Entry* a_caller, std::string_view a_call, Verdict a_why, APIResult a_result)
		{
			const auto why = ApiRules::Why(a_why);
			SKSE::log::warn("{} refused for {}: {}", a_call, a_caller ? a_caller->name : std::string("an unknown caller"), why);
			if (a_caller) {
				a_caller->problem = std::string(why);
			}
			return a_result;
		}

		APIResult Refuse(Entry* a_caller, std::string_view a_call, std::string_view a_why, APIResult a_result)
		{
			SKSE::log::warn("{} refused for {}: {}", a_call, a_caller ? a_caller->name : std::string("an unknown caller"), a_why);
			if (a_caller) {
				a_caller->problem = std::string(a_why);
			}
			return a_result;
		}

		// the work every function of the table shares: the main thread, the caller's handle, no exception out
		template <class F>
		APIResult Call(std::string_view a_call, IlluminatedCore::Handle a_handle, F&& a_work) noexcept
		{
			try {
				if (const auto refused = NotHere(a_call)) {
					return *refused;
				}
				const std::scoped_lock lock(gLock);
				Entry*                 caller = Find(a_handle);
				if (!caller) {
					SKSE::log::warn("{} refused: a handle Register did not give", a_call);
					return APIResult::kBadHandle;
				}
				caller->problem.clear();
				if (caller->off) {
					return Refuse(caller, a_call, kOffWhy, APIResult::kSwitchedOff);
				}
				return a_work(*caller);
			} catch (...) {
				try {
					SKSE::log::error("{}: stopped by an error", a_call);
				} catch (...) {
				}
				return APIResult::kFailed;
			}
		}

		APIResult SetShareOf(Entry& a_caller, std::string_view a_part, float a_share)
		{
			if (const auto verdict = ApiRules::JudgeShare(a_share); verdict != Verdict::kOK) {
				return Refuse(&a_caller, "SetShare", verdict, APIResult::kBadValue);
			}
			for (auto& [part, share] : a_caller.shares) {
				if (part == a_part) {
					share = a_share;
					return APIResult::kOK;
				}
			}
			a_caller.shares.emplace_back(std::string(a_part), a_share);
			return APIResult::kOK;
		}

		APIResult ClearShareOf(Entry& a_caller, std::string_view a_part)
		{
			std::erase_if(a_caller.shares, [a_part](const auto& a_line) { return a_line.first == a_part; });
			return APIResult::kOK;
		}

		// a part's name from a caller (null = every part); judged like a name when there is one
		[[nodiscard]] std::optional<std::string_view> PartOf(const char* a_part)
		{
			if (!a_part || !*a_part) {
				return std::string_view{};
			}
			if (ApiRules::JudgeName(a_part) != Verdict::kOK) {
				return std::nullopt;
			}
			return std::string_view{ a_part };
		}

		// ---------------------------------------------------------------- the table's functions
		std::uint32_t TableCoreVersion() noexcept
		{
			const auto version = VersionNow();
			return ApiRules::OneNumber(version.parts[0], version.parts[1], version.parts[2]);
		}

		IlluminatedCore::Lighting TableLightingFound() noexcept
		{
			return static_cast<IlluminatedCore::Lighting>(LightingFound());
		}

		bool TableIsPartAwake(const char* a_part) noexcept
		{
			try {
				return a_part && IsAwake(a_part);
			} catch (...) {
				return false;
			}
		}

		// a plugin names itself at post-load; a script whenever it runs (it hears moments by mod event, never by a hook-time call)
		APIResult RegisterAt(const char* a_name, const char* a_author, IlluminatedCore::Handle* a_out, bool a_script) noexcept
		{
			try {
				if (const auto refused = NotHere("Register")) {
					return *refused;
				}
				if (!a_out) {
					return APIResult::kBadValue;
				}
				*a_out = IlluminatedCore::kNoHandle;
				if (const auto verdict = ApiRules::JudgeName(a_name); verdict != Verdict::kOK) {
					return Refuse(nullptr, "Register", verdict, APIResult::kBadValue);
				}
				const char* author = a_author && ApiRules::JudgeName(a_author) == Verdict::kOK ? a_author : "";
				// an author's name breaking the name rule is left out, and the log says so: the mod then has no author to keep its
				// name from another author's mod
				if (a_author && *a_author && !*author) {
					SKSE::log::warn("Register: {}'s author name is left out ({})", a_name, ApiRules::Why(ApiRules::JudgeName(a_author)));
				}
				if (const auto verdict = a_script ? Verdict::kOK : ApiRules::JudgeHookTime(gStage.load()); verdict != Verdict::kOK) {
					return Refuse(nullptr, "Register", verdict, APIResult::kWrongMoment);
				}
				// the switch first, outside the list's lock (the kernel has its own)
				const bool             off = !UserRunsNow(a_name);
				const std::scoped_lock lock(gLock);
				if (auto* known = FindByName(a_name)) {
					// the same mod again (its plugin and its scripts may both name it): the same handle. A name taken by one author is
					// refused to another named author; a caller that names no author shares the name's handle (the interface has no way
					// to prove who calls)
					if (*author && !known->author.empty() && known->author != author) {
						return Refuse(nullptr, "Register", std::format("the name {} is already taken by {}'s mod", a_name, known->author),
							APIResult::kBadValue);
					}
					if (known->author.empty()) {
						known->author = author;
					}
					*a_out = static_cast<IlluminatedCore::Handle>(known - gCallers.data() + 1);
					known->problem = known->off ? std::string(kOffWhy) : std::string{};
					return known->off ? APIResult::kSwitchedOff : APIResult::kOK;
				}
				// a switched-off mod still gets its handle and its line: LastProblem then says why it was not let in
				gCallers.push_back(Entry{ a_name, author, off ? std::string(kOffWhy) : std::string{}, {}, {}, off });
				*a_out = static_cast<IlluminatedCore::Handle>(gCallers.size());
				SKSE::log::info("{} by {} uses the framework{}", a_name, *author ? author : "an unnamed author",
					off ? " - switched off on the Installed page, so every call of it is refused" : "");
				return off ? APIResult::kSwitchedOff : APIResult::kOK;
			} catch (...) {
				return APIResult::kFailed;
			}
		}

		APIResult TableRegister(const char* a_name, const char* a_author, IlluminatedCore::Handle* a_out) noexcept
		{
			return RegisterAt(a_name, a_author, a_out, false);
		}

		APIResult TableSetShare(IlluminatedCore::Handle a_handle, const char* a_part, float a_share) noexcept
		{
			return Call("SetShare", a_handle, [&](Entry& a_caller) {
				const auto part = PartOf(a_part);
				return part ? SetShareOf(a_caller, *part, a_share) : Refuse(&a_caller, "SetShare", Verdict::kNotPlain, APIResult::kBadValue);
			});
		}

		APIResult TableClearShare(IlluminatedCore::Handle a_handle, const char* a_part) noexcept
		{
			return Call("ClearShare", a_handle, [&](Entry& a_caller) {
				const auto part = PartOf(a_part);
				return part ? ClearShareOf(a_caller, *part) : Refuse(&a_caller, "ClearShare", Verdict::kNotPlain, APIResult::kBadValue);
			});
		}

		// the light calls: judged in full, then kNotYet until the light service of the object-light library is in (the plan, K)
		APIResult NotYet(Entry& a_caller, std::string_view a_call)
		{
			if (const auto verdict = ApiRules::JudgeLightTime(gStage.load()); verdict != Verdict::kOK) {
				return Refuse(&a_caller, a_call, verdict, APIResult::kWrongMoment);
			}
			return Refuse(&a_caller, a_call, "not in this version of the framework yet", APIResult::kNotYet);
		}

		APIResult TableMakeLight(IlluminatedCore::Handle a_handle, std::uint32_t, const char*, std::uint8_t, std::uint8_t, std::uint8_t,
			float a_radius, float a_fade, IlluminatedCore::LightID* a_out) noexcept
		{
			return Call("MakeLight", a_handle, [&](Entry& a_caller) {
				if (a_out) {
					*a_out = IlluminatedCore::kNoLight;
				}
				if (!a_out || !std::isfinite(a_radius) || a_radius <= 0.0f || !std::isfinite(a_fade) || a_fade < 0.0f) {
					return Refuse(&a_caller, "MakeLight", Verdict::kOutOfRange, APIResult::kBadValue);
				}
				return NotYet(a_caller, "MakeLight");
			});
		}

		APIResult TableReleaseLight(IlluminatedCore::Handle a_handle, IlluminatedCore::LightID) noexcept
		{
			return Call("ReleaseLight", a_handle, [&](Entry& a_caller) { return NotYet(a_caller, "ReleaseLight"); });
		}

		APIResult PulseCall(Entry& a_caller, std::string_view a_call, std::optional<Pulse::Kind> a_pulse, float a_depth)
		{
			if (!a_pulse) {
				return Refuse(&a_caller, a_call, Verdict::kUnknownPulse, APIResult::kNotFound);
			}
			if (const auto verdict = ApiRules::JudgeDepth(a_depth); verdict != Verdict::kOK) {
				return Refuse(&a_caller, a_call, verdict, APIResult::kBadValue);
			}
			return NotYet(a_caller, a_call);
		}

		APIResult TableSetPulse(IlluminatedCore::Handle a_handle, IlluminatedCore::LightID, IlluminatedCore::Pulse a_pulse, float a_depth) noexcept
		{
			return Call("SetPulse", a_handle, [&](Entry& a_caller) {
				return PulseCall(a_caller, "SetPulse", ApiRules::PulseOf(static_cast<std::uint32_t>(a_pulse)), a_depth);
			});
		}

		APIResult TableSetPulseByName(IlluminatedCore::Handle a_handle, IlluminatedCore::LightID, const char* a_name, float a_depth) noexcept
		{
			return Call("SetPulseByName", a_handle,
				[&](Entry& a_caller) { return PulseCall(a_caller, "SetPulseByName", ApiRules::PulseOf(a_name), a_depth); });
		}

		APIResult TableSetPulseKeys(IlluminatedCore::Handle a_handle, IlluminatedCore::LightID, const IlluminatedCore::PulseKey* a_keys,
			std::uint32_t a_count) noexcept
		{
			static_assert(sizeof(IlluminatedCore::PulseKey) == sizeof(ApiRules::Key));
			return Call("SetPulseKeys", a_handle, [&](Entry& a_caller) {
				// the header's key and the rule's key are the same two floats; each is copied, never cast across
				std::vector<ApiRules::Key> keys;
				if (a_keys && a_count <= DimmerKeys::kMostKeys) {
					keys.reserve(a_count);
					for (std::uint32_t i = 0; i < a_count; ++i) {
						keys.push_back(ApiRules::Key{ a_keys[i].time, a_keys[i].value });
					}
				}
				const auto verdict = keys.size() == a_count ? ApiRules::JudgeKeys(keys.data(), keys.size()) :
				                                              (a_keys ? Verdict::kTooManyKeys : Verdict::kTooFewKeys);
				if (verdict != Verdict::kOK) {
					return Refuse(&a_caller, "SetPulseKeys", verdict, APIResult::kBadValue);
				}
				return NotYet(a_caller, "SetPulseKeys");
			});
		}

		APIResult Listen(std::string_view a_call, IlluminatedCore::Handle a_handle, Listener a_listener) noexcept
		{
			return Call(a_call, a_handle, [&](Entry& a_caller) {
				if (!a_listener.moment && !a_listener.made) {
					return Refuse(&a_caller, a_call, Verdict::kNoText, APIResult::kBadValue);
				}
				if (const auto verdict = ApiRules::JudgeHookTime(gStage.load()); verdict != Verdict::kOK) {
					return Refuse(&a_caller, a_call, verdict, APIResult::kWrongMoment);
				}
				a_caller.listeners.push_back(a_listener);
				return APIResult::kOK;
			});
		}

		APIResult TableOnMoment(IlluminatedCore::Handle a_handle, IlluminatedCore::MomentCallback a_callback, void* a_user) noexcept
		{
			return Listen("OnMoment", a_handle, Listener{ a_callback, nullptr, a_user, false });
		}

		APIResult TableOnLightMade(IlluminatedCore::Handle a_handle, IlluminatedCore::LightMadeCallback a_callback, void* a_user) noexcept
		{
			return Listen("OnLightMade", a_handle, Listener{ nullptr, a_callback, a_user, false });
		}

		const IlluminatedCore::IVIlluminatedCore1 kTable{
			IlluminatedCore::kInterfaceVersion,
			static_cast<std::uint32_t>(sizeof(IlluminatedCore::IVIlluminatedCore1)),
			TableCoreVersion,
			TableLightingFound,
			TableIsPartAwake,
			TableRegister,
			TableSetShare,
			TableClearShare,
			TableMakeLight,
			TableReleaseLight,
			TableSetPulse,
			TableSetPulseByName,
			TableSetPulseKeys,
			TableOnMoment,
			TableOnLightMade,
		};

		// ---------------------------------------------------------------- the script functions
		// a script names its mod by name, not by handle: the same Entry, found under the lock
		template <class F>
		bool ScriptCall(std::string_view a_call, const RE::BSFixedString& a_mod, F&& a_work)
		{
			const std::string       name(a_mod.c_str() ? a_mod.c_str() : "");
			IlluminatedCore::Handle handle = IlluminatedCore::kNoHandle;
			{
				const std::scoped_lock lock(gLock);
				if (const auto* caller = FindByName(name)) {
					handle = static_cast<IlluminatedCore::Handle>(caller - gCallers.data() + 1);
				}
			}
			if (handle == IlluminatedCore::kNoHandle) {
				SKSE::log::warn("IlluminatedCore.{} refused: {} did not Register first", a_call, name.empty() ? "a mod with no name" : name);
				return false;
			}
			return a_work(handle) == APIResult::kOK;
		}

		// a script's call refused before it reaches the table (a value only a script can get wrong): its reason kept the same way
		bool ScriptRefuse(std::string_view a_call, const RE::BSFixedString& a_mod, std::string_view a_why)
		{
			const std::string      name(a_mod.c_str() ? a_mod.c_str() : "");
			const std::scoped_lock lock(gLock);
			static_cast<void>(Refuse(FindByName(name), a_call, a_why, APIResult::kBadValue));
			return false;
		}

		// every script function's body: no exception goes back into the game's script engine (a name copied, a list made, a log
		// line - each may throw on low memory). The work stops, the log says which call, and the script gets that call's own
		// failure answer: False, 0 or an empty text
		template <class R, class F>
		R Scripted(const char* a_call, F&& a_work) noexcept
		{
			try {
				return std::forward<F>(a_work)();
			} catch (...) {
				try {
					SKSE::log::error("IlluminatedCore.{}: stopped by an error", a_call);
				} catch (...) {
				}
				return R{};
			}
		}

		std::int32_t PapyrusCoreVersion(RE::StaticFunctionTag*)
		{
			return static_cast<std::int32_t>(TableCoreVersion());
		}

		std::int32_t PapyrusLightingFound(RE::StaticFunctionTag*)
		{
			return static_cast<std::int32_t>(LightingFound());
		}

		RE::BSFixedString PapyrusLightingName(RE::StaticFunctionTag*)
		{
			return Scripted<RE::BSFixedString>("LightingName", []() { return RE::BSFixedString(LightingName()); });
		}

		bool PapyrusIsPartAwake(RE::StaticFunctionTag*, RE::BSFixedString a_part)
		{
			return TableIsPartAwake(a_part.c_str());
		}

		RE::BSFixedString PapyrusMomentName(RE::StaticFunctionTag*, std::int32_t a_moment)
		{
			return Scripted<RE::BSFixedString>("MomentName", [a_moment]() {
				return a_moment < 0 ? RE::BSFixedString("") : RE::BSFixedString(ApiRules::MomentWord(static_cast<std::uint32_t>(a_moment)));
			});
		}

		bool PapyrusRegister(RE::StaticFunctionTag*, RE::BSFixedString a_mod, RE::BSFixedString a_author)
		{
			IlluminatedCore::Handle handle = IlluminatedCore::kNoHandle;
			return RegisterAt(a_mod.c_str(), a_author.c_str(), &handle, true) == APIResult::kOK;
		}

		RE::BSFixedString PapyrusLastProblem(RE::StaticFunctionTag*, RE::BSFixedString a_mod)
		{
			return Scripted<RE::BSFixedString>("LastProblem", [&]() {
				const std::scoped_lock lock(gLock);
				const Entry*           caller = FindByName(a_mod.c_str() ? a_mod.c_str() : "");
				return caller ? RE::BSFixedString(caller->problem) : RE::BSFixedString("that mod is not registered: Register was refused (the core's log names why) or never called");
			});
		}

		bool PapyrusSetShare(RE::StaticFunctionTag*, RE::BSFixedString a_mod, RE::BSFixedString a_part, float a_share)
		{
			return Scripted<bool>("SetShare", [&]() {
				return ScriptCall("SetShare", a_mod, [&](auto a_handle) { return TableSetShare(a_handle, a_part.c_str(), a_share); });
			});
		}

		bool PapyrusClearShare(RE::StaticFunctionTag*, RE::BSFixedString a_mod, RE::BSFixedString a_part)
		{
			return Scripted<bool>("ClearShare", [&]() {
				return ScriptCall("ClearShare", a_mod, [&](auto a_handle) { return TableClearShare(a_handle, a_part.c_str()); });
			});
		}

		std::int32_t PapyrusMakeLight(RE::StaticFunctionTag*, RE::BSFixedString a_mod, RE::TESObjectREFR* a_ref, RE::BSFixedString a_node,
			std::int32_t a_red, std::int32_t a_green, std::int32_t a_blue, float a_radius, float a_fade)
		{
			return Scripted<std::int32_t>("MakeLight", [&]() {
				IlluminatedCore::LightID light = IlluminatedCore::kNoLight;
				// a color outside 0-255 is refused whole, never held to the nearest channel in silence (ApiRules.h)
				const auto inRange = [](std::int32_t a_value) { return a_value >= 0 && a_value <= 255; };
				if (!inRange(a_red) || !inRange(a_green) || !inRange(a_blue)) {
					static_cast<void>(ScriptRefuse("MakeLight", a_mod, ApiRules::Why(Verdict::kOutOfRange)));
					return std::int32_t{ 0 };
				}
				ScriptCall("MakeLight", a_mod, [&](auto a_handle) {
					return TableMakeLight(a_handle, a_ref ? a_ref->GetFormID() : 0, a_node.c_str(), static_cast<std::uint8_t>(a_red),
						static_cast<std::uint8_t>(a_green), static_cast<std::uint8_t>(a_blue), a_radius, a_fade, &light);
				});
				return static_cast<std::int32_t>(light);
			});
		}

		bool PapyrusReleaseLight(RE::StaticFunctionTag*, RE::BSFixedString a_mod, std::int32_t a_light)
		{
			return Scripted<bool>("ReleaseLight", [&]() {
				return ScriptCall("ReleaseLight", a_mod,
					[&](auto a_handle) { return TableReleaseLight(a_handle, static_cast<IlluminatedCore::LightID>(a_light)); });
			});
		}

		bool PapyrusSetPulse(RE::StaticFunctionTag*, RE::BSFixedString a_mod, std::int32_t a_light, RE::BSFixedString a_pulse, float a_depth)
		{
			return Scripted<bool>("SetPulse", [&]() {
				return ScriptCall("SetPulse", a_mod, [&](auto a_handle) {
					return TableSetPulseByName(a_handle, static_cast<IlluminatedCore::LightID>(a_light), a_pulse.c_str(), a_depth);
				});
			});
		}

		bool PapyrusSetPulseKeys(RE::StaticFunctionTag*, RE::BSFixedString a_mod, std::int32_t a_light, std::vector<float> a_seconds,
			std::vector<float> a_factors)
		{
			return Scripted<bool>("SetPulseKeys", [&]() {
				if (a_seconds.size() != a_factors.size()) {
					return ScriptRefuse("SetPulseKeys", a_mod, "the seconds and the factors are lists of different lengths");
				}
				return ScriptCall("SetPulseKeys", a_mod, [&](auto a_handle) {
					std::vector<IlluminatedCore::PulseKey> keys;
					keys.reserve(a_seconds.size());
					for (std::size_t i = 0; i < a_seconds.size(); ++i) {
						keys.push_back(IlluminatedCore::PulseKey{ a_seconds[i], a_factors[i] });
					}
					return TableSetPulseKeys(a_handle, static_cast<IlluminatedCore::LightID>(a_light), keys.data(),
						static_cast<std::uint32_t>(keys.size()));
				});
			});
		}
	}

	void Open()
	{
		gMainThread.store(REX::W32::GetCurrentThreadId());
		gStage.store(Stage::kPostLoad);
	}

	void Idle()
	{
		gIdle.store(true);
	}

	void Seal()
	{
		gStage.store(Stage::kHooked);
	}

	void DataReady()
	{
		gStage.store(Stage::kDataReady);
	}

	void Heard(Lifecycle::Moment a_moment, bool a_ok)
	{
		const auto number = static_cast<std::uint32_t>(a_moment);
		const auto word = ApiRules::MomentWord(number);
		if (word.empty()) {
			return;
		}
		// every plugin's callback, outside the lock (a callback may call back in); a throw spends that callback for the session
		std::vector<std::pair<std::size_t, std::size_t>> calls;
		{
			const std::scoped_lock lock(gLock);
			for (std::size_t c = 0; c < gCallers.size(); ++c) {
				for (std::size_t l = 0; l < gCallers[c].listeners.size(); ++l) {
					if (gCallers[c].listeners[l].moment) {
						calls.emplace_back(c, l);
					}
				}
			}
		}
		for (const auto& [at, index] : calls) {
			// read again under the lock just before its call: a callback spent by a throw earlier in this round (the same callback
			// and user listened twice) is not called again
			Listener listener;
			{
				const std::scoped_lock lock(gLock);
				listener = gCallers[at].listeners[index];
			}
			if (listener.spent) {
				continue;
			}
			try {
				listener.moment(static_cast<IlluminatedCore::Moment>(number), a_ok, listener.user);
			} catch (...) {
				const std::scoped_lock lock(gLock);
				for (auto& kept : gCallers[at].listeners) {
					if (kept.moment == listener.moment && kept.user == listener.user) {
						kept.spent = true;
					}
				}
				SKSE::log::error("{}'s moment callback stopped by an error at {}; it is not called again this session", gCallers[at].name, word);
			}
		}
		// then every script that registered for the mod event
		if (auto* source = SKSE::GetModCallbackEventSource()) {
			SKSE::ModCallbackEvent event{ "IlluminatedCore_Moment", RE::BSFixedString(word), static_cast<float>(number), nullptr };
			source->SendEvent(&event);
		}
	}

	bool RegisterPapyrus(RE::BSScript::IVirtualMachine* a_vm)
	{
		if (!a_vm) {
			return false;
		}
		// SKSE's callback into the game's script engine: a registration that throws (its memory) ends here as a refusal, which
		// main.cpp logs
		try {
			constexpr const char* kScript = "IlluminatedCore";
			// the reads touch only the kernel's own any-thread answers: callable from the script threads, no frame's wait
			a_vm->RegisterFunction("CoreVersion", kScript, PapyrusCoreVersion, true);
			a_vm->RegisterFunction("LightingFound", kScript, PapyrusLightingFound, true);
			a_vm->RegisterFunction("LightingName", kScript, PapyrusLightingName, true);
			a_vm->RegisterFunction("IsPartAwake", kScript, PapyrusIsPartAwake, true);
			a_vm->RegisterFunction("MomentName", kScript, PapyrusMomentName, true);
			// everything that changes the framework runs on the main thread, where the table's own check wants it
			a_vm->RegisterFunction("Register", kScript, PapyrusRegister);
			a_vm->RegisterFunction("LastProblem", kScript, PapyrusLastProblem);
			a_vm->RegisterFunction("SetShare", kScript, PapyrusSetShare);
			a_vm->RegisterFunction("ClearShare", kScript, PapyrusClearShare);
			a_vm->RegisterFunction("MakeLight", kScript, PapyrusMakeLight);
			a_vm->RegisterFunction("ReleaseLight", kScript, PapyrusReleaseLight);
			a_vm->RegisterFunction("SetPulse", kScript, PapyrusSetPulse);
			a_vm->RegisterFunction("SetPulseKeys", kScript, PapyrusSetPulseKeys);
			SKSE::log::info("Papyrus: the IlluminatedCore script functions are registered");
			return true;
		} catch (...) {
			try {
				SKSE::log::error("Papyrus: registering the IlluminatedCore script functions stopped by an error");
			} catch (...) {
			}
			return false;
		}
	}

	bool Wanted()
	{
		const std::scoped_lock lock(gLock);
		return !gCallers.empty();
	}

	float OutsideShare(std::string_view a_part)
	{
		std::vector<float>     shares;
		const std::scoped_lock lock(gLock);
		for (const auto& caller : gCallers) {
			for (const auto& [part, share] : caller.shares) {
				if (part.empty() || part == a_part) {
					shares.push_back(share);
				}
			}
		}
		return ApiRules::OutsideVoice(shares);
	}

	std::vector<Caller> Callers()
	{
		std::vector<Caller>    out;
		const std::scoped_lock lock(gLock);
		out.reserve(gCallers.size());
		for (const auto& caller : gCallers) {
			out.push_back(Api::Caller{ caller.name, caller.author, caller.off });
		}
		return out;
	}
}

// the one export other plugins look for: the table for the interface version they were built on, null for a version this core
// does not serve
extern "C" __declspec(dllexport) void* IlluminatedCore_RequestPluginAPI(std::uint32_t a_version) noexcept
{
	if (!ApiRules::Serves(a_version)) {
		return nullptr;
	}
	return const_cast<IlluminatedCore::IVIlluminatedCore1*>(&Core::Api::kTable);
}
