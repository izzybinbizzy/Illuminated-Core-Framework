// Illuminated Core Framework: the rules the programming interface judges a caller's input by (IlluminatedCoreAPI.h)
// Copyright (C) 2026 izzydoingit
// GPL-3.0-or-later; see the LICENSE file.
//
// Nothing of the game in this file: the interface's shim (Api.cpp) asks these for every call before it touches the kernel, and
// the core's own tests check them off the game (ApiRulesChecks.h). Each rule refuses a bad input WHOLE and names why; nothing
// is held to a nearer number in silence, so a caller always learns that what it sent was not used.
//   - The version: the interface's number the caller was built on; the core serves every version from 1 to its own.
//   - A plugin's name: the line it gets on the Installed page; plain printable text, 1 to 63 characters.
//   - A share: Composer's rule for a voice (0 to Composer::kMost); many plugins' shares multiply into the one kOutside voice,
//     the product held to kMost as every voice's is.
//   - A pulse: a shape by number or by Pulse.h's name, at a depth of 0 to DimmerKeys::kMostDepth.
//   - A caller's own keys: a loop the game's dimmer can play as it is - judged whole, never mended.
//   - The moment: a hook-time call only up to the core's post-load (C21: the hook table is written at post-post-load); a light
//     only once the game's data has loaded and before the session is let go.

#pragma once

#include "Composer.h"
#include "DimmerKeys.h"
#include "Pulse.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <span>
#include <string_view>

namespace ApiRules
{
	// the interface's version this core serves (IlluminatedCoreAPI.h kInterfaceVersion of the same build)
	inline constexpr std::uint32_t kInterfaceVersion = 1;
	// a plugin name's longest length, in characters
	inline constexpr std::size_t kMostName = 63;
	// the longest loop of a caller's own keys, in seconds: a dimmer loop longer than this is a shape no light pulses in, and
	// usually seconds and thirtieths mixed up
	inline constexpr float kLongestLoop = 600.0f;

	enum class Verdict : std::uint8_t
	{
		kOK,
		kNoText,        // a null or empty text
		kTooLong,       // a text past its longest length
		kNotPlain,      // a text with a character outside printable ASCII, or a path sign
		kEdgeSpace,     // a name with a space at its start or end
		kBrokenNumber,  // not a number, or endless
		kOutOfRange,    // a number outside what the call takes
		kUnknownPulse,  // no pulse by that number or name
		kTooFewKeys,    // fewer than two keys
		kTooManyKeys,   // more keys than the dimmer holds
		kFirstNotZero,  // the first key is not at 0
		kNotRising,     // a key not later than the one before it
		kSeam,          // the last key's value differs from the first's (the loop would jump where it starts again)
		kLoopTooLong,   // the loop is longer than kLongestLoop
		kTooEarly,      // the call came before the moment it needs
		kTooLate,       // the call came after the last moment it may come
	};

	// the words a log line says for a verdict
	[[nodiscard]] constexpr std::string_view Why(Verdict a_verdict) noexcept
	{
		switch (a_verdict) {
		case Verdict::kOK:
			return "fine";
		case Verdict::kNoText:
			return "no text";
		case Verdict::kTooLong:
			return "text too long";
		case Verdict::kNotPlain:
			return "text with a character outside plain printable letters";
		case Verdict::kEdgeSpace:
			return "a name with a space at its start or end";
		case Verdict::kBrokenNumber:
			return "a broken number";
		case Verdict::kOutOfRange:
			return "a number outside what the call takes";
		case Verdict::kUnknownPulse:
			return "no such pulse";
		case Verdict::kTooFewKeys:
			return "fewer than two keys";
		case Verdict::kTooManyKeys:
			return "more keys than the game's dimmer holds";
		case Verdict::kFirstNotZero:
			return "the first key is not at 0 seconds";
		case Verdict::kNotRising:
			return "a key not later than the one before it";
		case Verdict::kSeam:
			return "the last key's value is not the first key's";
		case Verdict::kLoopTooLong:
			return "a loop longer than ten minutes";
		case Verdict::kTooEarly:
			return "called too early";
		case Verdict::kTooLate:
			return "called too late";
		}
		return "unknown";
	}

	// ------------------------------------------------------------------ the version
	// whether the core serves a caller built on a_requested
	[[nodiscard]] constexpr bool Serves(std::uint32_t a_requested) noexcept
	{
		return a_requested >= 1 && a_requested <= kInterfaceVersion;
	}

	// the core's version as one number (CoreVersion): major * 1,000,000 + minor * 1,000 + patch; a part past 999 cannot be told
	// apart and gives 0, which no real version reads as
	[[nodiscard]] constexpr std::uint32_t OneNumber(std::uint32_t a_major, std::uint32_t a_minor, std::uint32_t a_patch) noexcept
	{
		if (a_major > 999 || a_minor > 999 || a_patch > 999) {
			return 0;
		}
		return a_major * 1000000u + a_minor * 1000u + a_patch;
	}

	// ------------------------------------------------------------------ text
	// a plugin's name, an author's name or a part's name as a caller hands it in (a_text may be null)
	[[nodiscard]] constexpr Verdict JudgeName(const char* a_text) noexcept
	{
		if (!a_text || !*a_text) {
			return Verdict::kNoText;
		}
		std::size_t length = 0;
		for (const char* at = a_text; *at; ++at) {
			if (++length > kMostName) {
				return Verdict::kTooLong;
			}
			const char c = *at;
			// printable ASCII only; the path signs and the ini file's own signs would break the switches file's line
			if (c < 0x20 || c > 0x7E || c == '\\' || c == '/' || c == '=' || c == '[' || c == ']' || c == ';' || c == '#') {
				return Verdict::kNotPlain;
			}
			// the switches file keeps a name trimmed: "Glow " beside "Glow" would be two mods sharing one switch
			if (c == ' ' && (at == a_text || at[1] == '\0')) {
				return Verdict::kEdgeSpace;
			}
		}
		return Verdict::kOK;
	}

	// ------------------------------------------------------------------ shares
	[[nodiscard]] inline Verdict JudgeShare(float a_share) noexcept
	{
		if (!std::isfinite(a_share)) {
			return Verdict::kBrokenNumber;
		}
		if (a_share < 0.0f || a_share > Composer::kMost) {
			return Verdict::kOutOfRange;
		}
		return Verdict::kOK;
	}

	// every outside plugin's share on one light, as the one kOutside voice: their product, held to kMost at the end like
	// Composer::Product. Added as powers of two, so no count of plugins can overflow or underflow it and the order the plugins
	// registered in never changes the answer; any 0 is dark. An empty list is no say (1)
	[[nodiscard]] inline float OutsideVoice(std::span<const float> a_shares) noexcept
	{
		double power = 0.0;
		for (const float share : a_shares) {
			const float clean = Composer::Clean(share);
			if (clean == 0.0f) {
				return 0.0f;
			}
			power += std::log2(static_cast<double>(clean));
		}
		const double most = std::log2(static_cast<double>(Composer::kMost));
		return power >= most ? Composer::kMost : static_cast<float>(std::exp2(power));
	}

	// ------------------------------------------------------------------ pulses
	[[nodiscard]] inline Verdict JudgeDepth(float a_depth) noexcept
	{
		if (!std::isfinite(a_depth)) {
			return Verdict::kBrokenNumber;
		}
		if (a_depth < 0.0f || a_depth > DimmerKeys::kMostDepth) {
			return Verdict::kOutOfRange;
		}
		return Verdict::kOK;
	}

	// a pulse by the interface's number
	[[nodiscard]] constexpr std::optional<Pulse::Kind> PulseOf(std::uint32_t a_number) noexcept
	{
		if (a_number >= Pulse::kNames.size()) {
			return std::nullopt;
		}
		return static_cast<Pulse::Kind>(a_number);
	}

	// a pulse by its name (null or unknown: none found)
	[[nodiscard]] constexpr std::optional<Pulse::Kind> PulseOf(const char* a_name) noexcept
	{
		if (!a_name) {
			return std::nullopt;
		}
		return Pulse::KindOf(std::string_view{ a_name });
	}

	// ------------------------------------------------------------------ a caller's own keys
	struct Key
	{
		float time;
		float value;
	};

	// whether a caller's keys are a loop the dimmer plays as it is; a_bad gets the index of the first key that failed (the count
	// when the failure is the list's own)
	[[nodiscard]] inline Verdict JudgeKeys(const Key* a_keys, std::size_t a_count, std::size_t* a_bad = nullptr) noexcept
	{
		auto fail = [a_bad](Verdict a_verdict, std::size_t a_at) {
			if (a_bad) {
				*a_bad = a_at;
			}
			return a_verdict;
		};
		if (!a_keys || a_count < 2) {
			return fail(Verdict::kTooFewKeys, a_count);
		}
		if (a_count > DimmerKeys::kMostKeys) {
			return fail(Verdict::kTooManyKeys, a_count);
		}
		for (std::size_t i = 0; i < a_count; ++i) {
			const Key& key = a_keys[i];
			if (!std::isfinite(key.time) || !std::isfinite(key.value)) {
				return fail(Verdict::kBrokenNumber, i);
			}
			if (key.value < 0.0f || key.value > Composer::kMost) {
				return fail(Verdict::kOutOfRange, i);
			}
			if (i == 0) {
				if (key.time != 0.0f) {
					return fail(Verdict::kFirstNotZero, 0);
				}
			} else if (!(key.time > a_keys[i - 1].time)) {
				return fail(Verdict::kNotRising, i);
			}
		}
		if (a_keys[a_count - 1].time > kLongestLoop) {
			return fail(Verdict::kLoopTooLong, a_count - 1);
		}
		// the seam: the dimmer goes from the last key straight to the first; a step there smaller than the composer sees is none
		const float first = a_keys[0].value;
		const float last = a_keys[a_count - 1].value;
		const float larger = first > last ? first : last;
		if (std::abs(first - last) > larger * Composer::kSeen) {
			return fail(Verdict::kSeam, a_count - 1);
		}
		return Verdict::kOK;
	}

	// ------------------------------------------------------------------ the moment
	// a moment's word for scripts and plugins, by the kernel's Lifecycle number (post-load is no moment a caller hears: its
	// table is only handed out from then on); "" for none
	[[nodiscard]] constexpr std::string_view MomentWord(std::uint32_t a_moment) noexcept
	{
		constexpr std::string_view kWords[]{ "", "DataLoad", "AfterAllPlugins", "PreLoadGame", "NewGame", "PostLoadGame",
			"LightsDropped" };
		return a_moment < std::size(kWords) ? kWords[a_moment] : std::string_view{};
	}

	// where the session is, as the shim knows it (the kernel's Lifecycle moments it has seen)
	enum class Stage : std::uint8_t
	{
		kLoading,    // before the core's post-load: no table handed out yet
		kPostLoad,   // the core's post-load ran; other plugins' post-load messages still come
		kHooked,     // post-post-load: the hook table is written; a new hook-time handler is too late
		kDataReady,  // the game's data loaded
	};

	// a call that changes what the core hooks (Register for a plugin, a moment or light callback): up to and at post-load. A share
	// is taken at any moment
	[[nodiscard]] constexpr Verdict JudgeHookTime(Stage a_stage) noexcept
	{
		if (a_stage == Stage::kLoading) {
			return Verdict::kTooEarly;
		}
		return a_stage == Stage::kPostLoad ? Verdict::kOK : Verdict::kTooLate;
	}

	// a call that makes or changes a light: only once the game's data has loaded
	[[nodiscard]] constexpr Verdict JudgeLightTime(Stage a_stage) noexcept
	{
		return a_stage == Stage::kDataReady ? Verdict::kOK : Verdict::kTooEarly;
	}
}
