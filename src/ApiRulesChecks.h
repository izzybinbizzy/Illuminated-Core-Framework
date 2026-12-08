// Illuminated Core Framework: the off-game checks of ApiRules.h (no game needed), run by the core's own tests: call Run with the
// test's check function and add kCount to its floor
// Copyright (C) 2026 izzydoingit
// GPL-3.0-or-later; see the LICENSE file.

#pragma once

#include "ApiRules.h"
#include "Lifecycle.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <vector>

namespace ApiRulesChecks
{
	using Check = void (*)(bool a_ok, const char* a_what, int a_line);

	// the checks one Run makes (raise it when checks are added)
	inline constexpr int kCount = 78;

#define CORE_CHECK(...) a_check((__VA_ARGS__), #__VA_ARGS__, __LINE__)

	inline bool Near(float a_got, float a_want) noexcept
	{
		return std::abs(a_got - a_want) <= 1e-6f * (std::abs(a_want) > 1.0f ? std::abs(a_want) : 1.0f);
	}

	inline void Run(Check a_check)
	{
		using namespace ApiRules;
		const float nan = std::numeric_limits<float>::quiet_NaN();
		const float inf = std::numeric_limits<float>::infinity();

		// the version: 1 is served, 0 and a later one are not
		CORE_CHECK(Serves(1));
		CORE_CHECK(!Serves(0));
		CORE_CHECK(!Serves(kInterfaceVersion + 1));
		CORE_CHECK(OneNumber(1, 0, 0) == 1000000u);
		CORE_CHECK(OneNumber(4, 12, 3) == 4012003u);
		CORE_CHECK(OneNumber(1000, 0, 0) == 0u && OneNumber(1, 1000, 0) == 0u && OneNumber(1, 0, 1000) == 0u);
		CORE_CHECK(OneNumber(999, 999, 999) == 999999999u);

		// names: plain text of 1 to 63 characters
		CORE_CHECK(JudgeName("ReticleArcs") == Verdict::kOK);
		CORE_CHECK(JudgeName("Some Author's Mod 2") == Verdict::kOK);
		CORE_CHECK(JudgeName(nullptr) == Verdict::kNoText);
		CORE_CHECK(JudgeName("") == Verdict::kNoText);
		CORE_CHECK(JudgeName("a/b") == Verdict::kNotPlain);
		CORE_CHECK(JudgeName("a\\b") == Verdict::kNotPlain);
		CORE_CHECK(JudgeName("key=value") == Verdict::kNotPlain);
		CORE_CHECK(JudgeName("[section]") == Verdict::kNotPlain);
		CORE_CHECK(JudgeName("tab\there") == Verdict::kNotPlain);
		CORE_CHECK(JudgeName("caf\xC3\xA9") == Verdict::kNotPlain);
		// one mod, one name: a space at either end would give "Glow " a line of its own beside "Glow" with one switch for both
		CORE_CHECK(JudgeName("Glow ") == Verdict::kEdgeSpace);
		CORE_CHECK(JudgeName(" Glow") == Verdict::kEdgeSpace);
		CORE_CHECK(JudgeName(" ") == Verdict::kEdgeSpace);
		CORE_CHECK(JudgeName("A Glow") == Verdict::kOK);
		CORE_CHECK(!Why(Verdict::kEdgeSpace).empty() && Why(Verdict::kEdgeSpace) != Why(Verdict::kNotPlain));
		{
			std::array<char, kMostName + 2> longest{};
			for (std::size_t i = 0; i < kMostName; ++i) {
				longest[i] = 'a';
			}
			CORE_CHECK(JudgeName(longest.data()) == Verdict::kOK);
			longest[kMostName] = 'a';
			CORE_CHECK(JudgeName(longest.data()) == Verdict::kTooLong);
		}

		// shares: 0 to kMost, a broken one refused
		CORE_CHECK(JudgeShare(0.0f) == Verdict::kOK);
		CORE_CHECK(JudgeShare(1.0f) == Verdict::kOK);
		CORE_CHECK(JudgeShare(Composer::kMost) == Verdict::kOK);
		CORE_CHECK(JudgeShare(Composer::kMost * 1.01f) == Verdict::kOutOfRange);
		CORE_CHECK(JudgeShare(-0.01f) == Verdict::kOutOfRange);
		CORE_CHECK(JudgeShare(nan) == Verdict::kBrokenNumber);
		CORE_CHECK(JudgeShare(inf) == Verdict::kBrokenNumber);

		// the outside voice: the product of every plugin's share, held to kMost, any 0 dark, order free
		CORE_CHECK(OutsideVoice({}) == 1.0f);
		{
			const std::array<float, 2> two{ 0.5f, 0.5f };
			CORE_CHECK(OutsideVoice(two) == 0.25f);
			const std::array<float, 3> held{ 8.0f, 8.0f, 0.5f };
			CORE_CHECK(OutsideVoice(held) == 16.0f);
			const std::array<float, 3> back{ 8.0f, 8.0f, 0.125f };
			CORE_CHECK(OutsideVoice(back) == 8.0f);
			const std::array<float, 3> backOrder{ 0.125f, 8.0f, 8.0f };
			CORE_CHECK(OutsideVoice(backOrder) == OutsideVoice(back));
			const std::array<float, 3> dark{ 16.0f, 0.0f, 16.0f };
			CORE_CHECK(OutsideVoice(dark) == 0.0f);
			const std::array<float, 2> odd{ 0.3f, 3.0f };
			CORE_CHECK(Near(OutsideVoice(odd), 0.9f));
			// many plugins at the most cannot overflow, many at a little cannot leave a broken number
			std::vector<float> many(4096, Composer::kMost);
			CORE_CHECK(OutsideVoice(many) == Composer::kMost);
			std::vector<float> few(4096, 1.0f / 1024.0f);
			const float        tiny = OutsideVoice(few);
			CORE_CHECK(tiny >= 0.0f && tiny < 1e-30f && std::isfinite(tiny));
		}

		// depth: 0 to DimmerKeys::kMostDepth
		CORE_CHECK(JudgeDepth(0.0f) == Verdict::kOK);
		CORE_CHECK(JudgeDepth(DimmerKeys::kMostDepth) == Verdict::kOK);
		CORE_CHECK(JudgeDepth(DimmerKeys::kMostDepth + 0.01f) == Verdict::kOutOfRange);
		CORE_CHECK(JudgeDepth(-0.5f) == Verdict::kOutOfRange);
		CORE_CHECK(JudgeDepth(nan) == Verdict::kBrokenNumber);

		// pulses by number and by name, the interface's numbers the same as Pulse.h's
		CORE_CHECK(PulseOf(0u) == Pulse::Kind::kNone);
		CORE_CHECK(PulseOf(1u) == Pulse::Kind::kFire);
		CORE_CHECK(PulseOf(14u) == Pulse::Kind::kRune);
		CORE_CHECK(!PulseOf(15u).has_value());
		CORE_CHECK(PulseOf("ward") == Pulse::Kind::kWard);
		CORE_CHECK(PulseOf("absorbmagicka") == Pulse::Kind::kAbsorbMagicka);
		CORE_CHECK(!PulseOf("Ward").has_value() && !PulseOf("").has_value() && !PulseOf(static_cast<const char*>(nullptr)).has_value());

		// keys: a loop the dimmer plays as it is
		{
			const std::array<Key, 3> good{ Key{ 0.0f, 1.0f }, Key{ 0.5f, 0.4f }, Key{ 1.0f, 1.0f } };
			CORE_CHECK(JudgeKeys(good.data(), good.size()) == Verdict::kOK);
			CORE_CHECK(JudgeKeys(good.data(), 1) == Verdict::kTooFewKeys);
			CORE_CHECK(JudgeKeys(nullptr, 3) == Verdict::kTooFewKeys);
			const std::array<Key, 3> late{ Key{ 0.1f, 1.0f }, Key{ 0.5f, 0.4f }, Key{ 1.0f, 1.0f } };
			CORE_CHECK(JudgeKeys(late.data(), late.size()) == Verdict::kFirstNotZero);
			std::size_t              bad = 99;
			const std::array<Key, 4> still{ Key{ 0.0f, 1.0f }, Key{ 0.5f, 0.4f }, Key{ 0.5f, 0.6f }, Key{ 1.0f, 1.0f } };
			CORE_CHECK(JudgeKeys(still.data(), still.size(), &bad) == Verdict::kNotRising && bad == 2);
			const std::array<Key, 3> back{ Key{ 0.0f, 1.0f }, Key{ 0.5f, 0.4f }, Key{ 0.25f, 1.0f } };
			CORE_CHECK(JudgeKeys(back.data(), back.size(), &bad) == Verdict::kNotRising && bad == 2);
			const std::array<Key, 3> step{ Key{ 0.0f, 1.0f }, Key{ 0.5f, 0.4f }, Key{ 1.0f, 0.9f } };
			CORE_CHECK(JudgeKeys(step.data(), step.size()) == Verdict::kSeam);
			const std::array<Key, 2> unseen{ Key{ 0.0f, 1.0f }, Key{ 1.0f, 1.0f + Composer::kSeen * 0.5f } };
			CORE_CHECK(JudgeKeys(unseen.data(), unseen.size()) == Verdict::kOK);
			const std::array<Key, 3> broken{ Key{ 0.0f, 1.0f }, Key{ 0.5f, nan }, Key{ 1.0f, 1.0f } };
			CORE_CHECK(JudgeKeys(broken.data(), broken.size(), &bad) == Verdict::kBrokenNumber && bad == 1);
			const std::array<Key, 3> brokenTime{ Key{ 0.0f, 1.0f }, Key{ inf, 0.4f }, Key{ 1.0f, 1.0f } };
			CORE_CHECK(JudgeKeys(brokenTime.data(), brokenTime.size()) == Verdict::kBrokenNumber);
			const std::array<Key, 3> bright{ Key{ 0.0f, 1.0f }, Key{ 0.5f, 17.0f }, Key{ 1.0f, 1.0f } };
			CORE_CHECK(JudgeKeys(bright.data(), bright.size()) == Verdict::kOutOfRange);
			const std::array<Key, 3> below{ Key{ 0.0f, 1.0f }, Key{ 0.5f, -0.1f }, Key{ 1.0f, 1.0f } };
			CORE_CHECK(JudgeKeys(below.data(), below.size()) == Verdict::kOutOfRange);
			const std::array<Key, 2> longLoop{ Key{ 0.0f, 1.0f }, Key{ kLongestLoop + 1.0f, 1.0f } };
			CORE_CHECK(JudgeKeys(longLoop.data(), longLoop.size()) == Verdict::kLoopTooLong);
			// a dark loop is a loop
			const std::array<Key, 2> darkLoop{ Key{ 0.0f, 0.0f }, Key{ 1.0f, 0.0f } };
			CORE_CHECK(JudgeKeys(darkLoop.data(), darkLoop.size()) == Verdict::kOK);
			// the most keys the dimmer holds, and one more
			std::vector<Key> most(DimmerKeys::kMostKeys);
			for (std::size_t i = 0; i < most.size(); ++i) {
				most[i] = Key{ static_cast<float>(i) / 30.0f, 1.0f };
			}
			CORE_CHECK(JudgeKeys(most.data(), most.size()) == Verdict::kOK);
			most.push_back(Key{ static_cast<float>(most.size()) / 30.0f, 1.0f });
			CORE_CHECK(JudgeKeys(most.data(), most.size()) == Verdict::kTooManyKeys);
		}

		// the moment: hook-time calls at post-load only, lights only once the data loaded
		CORE_CHECK(JudgeHookTime(Stage::kLoading) == Verdict::kTooEarly);
		CORE_CHECK(JudgeHookTime(Stage::kPostLoad) == Verdict::kOK);
		CORE_CHECK(JudgeHookTime(Stage::kHooked) == Verdict::kTooLate);
		CORE_CHECK(JudgeHookTime(Stage::kDataReady) == Verdict::kTooLate);
		CORE_CHECK(JudgeLightTime(Stage::kPostLoad) == Verdict::kTooEarly);
		CORE_CHECK(JudgeLightTime(Stage::kDataReady) == Verdict::kOK);

		// the moments' words follow the kernel's numbers; post-load and past the last are no word
		CORE_CHECK(MomentWord(static_cast<std::uint32_t>(Lifecycle::Moment::kDataLoad)) == "DataLoad");
		CORE_CHECK(MomentWord(static_cast<std::uint32_t>(Lifecycle::Moment::kLightsDropped)) == "LightsDropped");
		CORE_CHECK(MomentWord(static_cast<std::uint32_t>(Lifecycle::Moment::kPostLoad)).empty() && MomentWord(7).empty());

		// every verdict has its words
		CORE_CHECK(Why(Verdict::kSeam) != Why(Verdict::kOK) && !Why(Verdict::kTooLate).empty());
	}

#undef CORE_CHECK
}
