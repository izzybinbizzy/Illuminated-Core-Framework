// Illuminated Core Framework: the off-game tests (no game needed). Built and run under clang's address and undefined-behavior checkers.
// Copyright (C) 2026 izzydoingit
// GPL-3.0-or-later; see the LICENSE file.
//
// The kernel's own game-free code, then the check sets the shared files ship (each ran once per carrying plugin before).

#include "ApiRulesChecks.h"
#include "ComposerChecks.h"
#include "DimmerKeysChecks.h"
#include "DraftedManifests.h"
#include "HookDispatchChecks.h"
#include "LifecycleChecks.h"
#include "ManifestText.h"
#include "ObjectRowsChecks.h"
#include "SurveyText.h"
#include "SwitchesText.h"

#include "AdvancedSettingsChecks.h"
#include "EnbShaderLightsChecks.h"
#include "FloorLightChecks.h"
#include "NoteRingChecks.h"
#include "Po3TweaksChecks.h"
#include "RowParkChecks.h"
#include "SettingsFileChecks.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <format>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
	int  gChecks = 0;
	int  gFails = 0;
	bool gBench = false;

	void Check(bool a_ok, const char* a_what, int a_line)
	{
		++gChecks;
		if (!a_ok) {
			++gFails;
			std::printf("FAIL line %d: %s\n", a_line, a_what);
		}
	}

// variadic: a check may hold a braced list with commas of its own
#define CHECK(...) Check((__VA_ARGS__), #__VA_ARGS__, __LINE__)

	using namespace ManifestText;

	constexpr std::array<Known, 2>            kKnown{ { { "illuminated", Version{ { 4, 0, 0 } }, true }, { "wards", Version{ { 5, 0, 0 } }, false } } };
	constexpr std::array<std::string_view, 2> kFeatures{ "record-slots", "fading" };
	constexpr Version                         kCoreNow{ { 1, 2, 0 } };

	// a module file of format 2 naming its MMSF manifest; a_more is added inside the braces (starting with a comma)
	std::string ModuleText(std::string_view a_module, std::string_view a_mmsf, std::string_view a_more = {})
	{
		return std::format(R"({{"format":2,"module":"{}","mmsf":"{}"{}}})", a_module, a_mmsf, a_more);
	}

	// an MMSF manifest as a mod built for the Core ships it: a requirement on MMSF itself and one on the Core; the Core's highest
	// version and the notice only when given
	std::string MmsfText(std::string_view a_id, std::string_view a_version, std::string_view a_lowest = "1.0.0", std::string_view a_max = {},
		std::string_view a_notice = {})
	{
		std::string need = std::format(R"({{"id":"IlluminatedCoreFramework","minimumVersion":"{}","Required":true)", a_lowest);
		if (!a_max.empty()) {
			need += std::format(R"(,"maximumVersion":"{}")", a_max);
		}
		if (!a_notice.empty()) {
			need += std::format(R"(,"notification":"{}")", a_notice);
		}
		need += "}";
		return std::format(R"({{"MMSFManifest":true,"id":"{}","version":"{}","detailedLogging":false,"notifications":true,)"
						   R"("compatibility":[{{"id":"MMSF","minimumVersion":"1.0"}},{}]}})",
			a_id, a_version, need);
	}

	// MMSF fixtures have to parse: one that does not is a failed check of its own, never a verdict that happens to match
	std::vector<Mmsf> MmsfList(std::initializer_list<std::string> a_texts)
	{
		std::vector<Mmsf> out;
		for (const auto& text : a_texts) {
			auto read = ParseMmsf(text);
			Check(read.mmsf.has_value(), text.c_str(), __LINE__);
			if (read.mmsf) {
				out.push_back(std::move(*read.mmsf));
			}
		}
		return out;
	}

	// a verdict's fixture has to parse too
	Verdict JudgeText(const std::string& a_module, std::initializer_list<std::string> a_mmsf)
	{
		const auto read = Parse(a_module);
		Check(read.manifest.has_value(), a_module.c_str(), __LINE__);
		const auto all = MmsfList(a_mmsf);
		return read.manifest ? Judge(*read.manifest, all, kKnown, kCoreNow, kFeatures) : Verdict::kUnknownModule;
	}

	// a failed size check must not turn into a read past the end: the item, or an empty one
	template <class T>
	[[nodiscard]] const T& ItemAt(const std::vector<T>& a_list, std::size_t a_index)
	{
		static const T kNone{};
		return a_index < a_list.size() ? a_list[a_index] : kNone;
	}

	// one check set run against the count it names: fewer is a set cut short, more is a count that fell behind its checks
	void RunSet(void (*a_run)(void (*)(bool, const char*, int)), int a_named, const char* a_what)
	{
		const int before = gChecks;
		a_run(Check);
		Check(gChecks - before == a_named, a_what, __LINE__);
	}

	void Versions()
	{
		CHECK(ParseVersion("1") == Version{ { 1, 0, 0 } });
		CHECK(ParseVersion("1.2") == Version{ { 1, 2, 0 } });
		CHECK(ParseVersion("1.2.3") == Version{ { 1, 2, 3 } });
		CHECK(ParseVersion("10.0.1") > ParseVersion("9.99.99"));
		CHECK(ParseVersion("1.2.0") == ParseVersion("1.2"));
		for (const char* bad : { "", ".", "1.", ".1", "1..2", "1.2.3.4", "a", "1.x", "-1", "1.2 ", " 1", "1e3", "4294967296000", "0x10" }) {
			CHECK(!ParseVersion(bad).has_value());
		}
		CHECK(Shown(Version{ { 1, 2, 3 } }) == "1.2.3");
	}

	void Reading()
	{
		const auto good = Parse(R"({"format":2,"module":"illuminated","title":"Illuminated - Spell Lighting NG","mmsf":"IlluminatedSpellLightingNG",)"
								R"("needs":["record-slots","fading"]})");
		CHECK(good.manifest.has_value() && good.problem.empty());
		if (good.manifest) {
			const auto& m = *good.manifest;
			CHECK(m.module == "illuminated" && m.title == "Illuminated - Spell Lighting NG");
			CHECK(m.mmsf == "IlluminatedSpellLightingNG" && m.needs.size() == 2);
		}
		// a byte order mark is passed; a title left out or not plain falls back to the module's id
		const auto bare = Parse("\xEF\xBB\xBF{\"format\":2,\"module\":\"wards\",\"mmsf\":\"DynamicWards\",\"title\":\"two\\nlines\"}");
		CHECK(bare.manifest.has_value());
		if (bare.manifest) {
			CHECK(bare.manifest->title == "wards" && bare.manifest->needs.empty());
		}
		// < and > never reach a message box: a title with one falls back to the id; an id or an MMSF name with one is refused
		const auto marked = Parse(R"({"format":2,"module":"wards","title":"<font size='60'>X","mmsf":"DynamicWards"})");
		CHECK(marked.manifest.has_value());
		if (marked.manifest) {
			CHECK(marked.manifest->title == "wards");
		}
		CHECK(!Parse(R"({"format":2,"module":"<wards>","mmsf":"DynamicWards"})").manifest.has_value());
		CHECK(!Parse(R"({"format":2,"module":"wards","mmsf":"<b>"})").manifest.has_value());
		CHECK(!Plain("a<b", 10) && !Plain("a>b", 10) && Plain("a - b (c)", 10));
		// every broken file gives a sentence and no manifest, and nothing throws; format 1 (never released) is not read
		for (const char* bad : { "", "{", "[]", "7", "null", R"({"format":1,"module":"wards","dataVersion":"5","needsCore":"1"})",
				 R"({"format":"2","module":"wards","mmsf":"DynamicWards"})", R"({"format":2,"mmsf":"DynamicWards"})",
				 R"({"format":2,"module":7,"mmsf":"DynamicWards"})", R"({"format":2,"module":"wards"})", R"({"format":2,"module":"wards","mmsf":7})",
				 R"({"format":2,"module":"wards","mmsf":""})", R"({"format":2,"module":"wards","mmsf":"DynamicWards","needs":"fading"})",
				 R"({"format":2,"module":"wards","mmsf":"DynamicWards","needs":[1]})" }) {
			const auto read = Parse(bad);
			CHECK(!read.manifest.has_value() && !read.problem.empty() && Plain(read.problem, 200));
		}
		// a module id too long for a box, an MMSF name too long, and a needs list too long, are refused
		CHECK(!Parse(ModuleText(std::string(40, 'm'), "DynamicWards")).manifest.has_value());
		CHECK(!Parse(ModuleText("wards", std::string(80, 'm'))).manifest.has_value());
		std::string many = R"(,"needs":[)";
		for (int i = 0; i < 40; ++i) {
			many += i ? ",\"n\"" : "\"n\"";
		}
		CHECK(!Parse(ModuleText("wards", "DynamicWards", many + "]")).manifest.has_value());
		// deep nesting and binary bytes are only a broken file
		CHECK(!Parse(std::string(5000, '[')).manifest.has_value());
		CHECK(!Parse(std::string_view("\x00\xFF\xFE{", 4)).manifest.has_value());
	}

	// MMSF's manifests as the Core reads them (Minizbot2012/MMSF main a0912a8, CompatibilityManifest.h)
	void MmsfReading()
	{
		const auto good = ParseMmsf(MmsfText("IlluminatedSpellLightingNG", "4.0.0", "1.0.0", "1.99.99", "A plain line."));
		CHECK(good.mmsf.has_value() && good.problem.empty() && !good.notOurs);
		if (good.mmsf) {
			const auto& m = *good.mmsf;
			CHECK(m.id == "IlluminatedSpellLightingNG" && m.version == Version{ { 4, 0, 0 } } && m.needsCore == Version{ { 1, 0, 0 } });
			CHECK(m.needsCoreMax == Version{ { 1, 99, 99 } } && m.notice == "A plain line.");
		}
		// the Core's id in any case; a notice that is not plain is dropped
		const auto lower = ParseMmsf(R"({"MMSFManifest":true,"id":"X","version":"2","compatibility":[{"id":"illuminatedcoreframework",)"
									 R"("minimumVersion":"1.1","notification":"a <b> c"}]})");
		CHECK(lower.mmsf.has_value());
		if (lower.mmsf) {
			CHECK(lower.mmsf->needsCore == Version{ { 1, 1, 0 } } && !lower.mmsf->needsCoreMax.has_value() && lower.mmsf->notice.empty());
		}
		// a manifest naming no Core needs none; a byte order mark is passed, and marked (MMSF's own reader may refuse that file)
		const auto noCore = ParseMmsf("\xEF\xBB\xBF{\"MMSFManifest\":true,\"id\":\"Y\",\"version\":\"1.0\"}");
		CHECK(noCore.mmsf.has_value());
		if (noCore.mmsf) {
			CHECK(noCore.mmsf->needsCore == Version{} && noCore.mmsf->version == Version{ { 1, 0, 0 } } && noCore.mmsf->marked);
		}
		CHECK(good.mmsf && !good.mmsf->marked && good.mmsf->problem.empty());
		// a field MMSF does not know is passed over, and another mod's requirement is MMSF's business, even one the Core could not read
		CHECK(ParseMmsf(R"({"MMSFManifest":true,"id":"Z","version":"1","someone":{"else":[1,2]}})").mmsf.has_value());
		CHECK(ParseMmsf(R"({"MMSFManifest":true,"id":"A","version":"1","compatibility":[{"id":"Other","minimumVersion":"x"},{"notId":1}]})").mmsf.has_value());
		// a *settings.json MMSF passes over (no { }, no "MMSFManifest": true, no id or no version) is never the Core's to judge: no
		// manifest, marked as none of ours, its reason kept only for the log's lowest level; nothing thrown
		for (const char* other : { R"({"fSomeSetting":1.5})", R"({"MMSFManifest":false,"id":"A","version":"1"})", R"({"MMSFManifest":"true","id":"A","version":"1"})",
				 "", "{", "[]", "null", R"({"MMSFManifest":true,"version":"1"})", R"({"MMSFManifest":true,"id":"","version":"1"})", R"({"MMSFManifest":true,"id":"A"})",
				 R"({"MMSFManifest":true,"id":"A","version":""})", R"({"MMSFManifest":true,"id":7,"version":"1"})" }) {
			const auto read = ParseMmsf(other);
			CHECK(read.notOurs && !read.mmsf.has_value() && Plain(read.problem, 200));
		}
		CHECK(ParseMmsf(std::string(5000, '[')).notOurs && ParseMmsf(std::string_view("\x00\xFF\xFE{", 4)).notOurs);
		// a manifest MMSF loads that the Core cannot judge by: kept with its id and the reason (only a module naming it shows that),
		// never refused as though it were not there - an id of any length or letters is MMSF's to accept
		for (const char* bad : { R"({"MMSFManifest":true,"id":"A","version":"1.2.3.4"})",
				 R"({"MMSFManifest":true,"id":"A","version":"1","compatibility":{}})", R"({"MMSFManifest":true,"id":"A","version":"1","compatibility":[7]})",
				 R"({"MMSFManifest":true,"id":"A","version":"1","compatibility":[{"id":"IlluminatedCoreFramework"}]})",
				 R"({"MMSFManifest":true,"id":"A","version":"1","compatibility":[{"id":"IlluminatedCoreFramework","minimumVersion":"1","maximumVersion":"x"}]})",
				 R"({"MMSFManifest":true,"id":"A","version":"1","compatibility":[{"id":"IlluminatedCoreFramework","minimumVersion":"2.0","maximumVersion":"1.9.9"}]})",
				 R"({"MMSFManifest":true,"id":"A","version":"1","compatibility":[{"id":"IlluminatedCoreFramework","minimumVersion":"1"},)"
				 R"({"id":"ILLUMINATEDCOREFRAMEWORK","minimumVersion":"1"}]})" }) {
			const auto read = ParseMmsf(bad);
			CHECK(read.mmsf.has_value() && !read.notOurs && !read.problem.empty() && Plain(read.problem, 200));
			if (read.mmsf) {
				CHECK(read.mmsf->id == "A" && read.mmsf->problem == read.problem);
			}
		}
		// a known field of another kind than MMSF's typed reader reads makes MMSF read none of the file, another mod's requirement
		// included: kept with its id and the field named, so the Core never counts that copy as read by MMSF
		for (const char* wrong : { R"({"MMSFManifest":true,"id":"A","version":"1","notifications":"bad"})",
				 R"({"MMSFManifest":true,"id":"A","version":"1","detailedLogging":1})", R"({"MMSFManifest":true,"id":"A","version":"1","notifications":null,"compatibility":[]})",
				 R"({"MMSFManifest":true,"id":"A","version":"1","compatibility":[{"id":"Other","minimumVersion":1}]})",
				 R"({"MMSFManifest":true,"id":"A","version":"1","compatibility":[{"id":"Other","minimumVersion":"1","Required":"yes"}]})",
				 R"({"MMSFManifest":true,"id":"A","version":"1","compatibility":[{"id":"Other","minimumVersion":"1","notification":5}]})",
				 R"({"MMSFManifest":true,"id":"A","version":"1","compatibility":[{"id":"IlluminatedCoreFramework","minimumVersion":"1","maximumVersion":2}]})" }) {
			const auto read = ParseMmsf(wrong);
			CHECK(read.mmsf.has_value() && !read.notOurs && read.problem.find("another kind") != std::string::npos && Plain(read.problem, 200));
		}
		// the place of the wrong field is named: a requirement's key is never mistaken for the manifest's own
		CHECK(ParseMmsf(R"({"MMSFManifest":true,"id":"A","version":"1","compatibility":[{"id":7,"minimumVersion":"1"}]})").problem.starts_with("a \"compatibility\" entry's \"id\" holds"));
		CHECK(ParseMmsf(R"({"MMSFManifest":true,"id":"A","version":"1","notifications":"bad"})").problem.starts_with("its \"notifications\" holds"));
		// a key written twice counts by its first copy, as MMSF's reader takes it, at the top and inside a requirement
		CHECK(ParseMmsf(R"({"MMSFManifest":true,"id":"A","version":"1","notifications":"bad","notifications":true})").problem.find("another kind") !=
			  std::string::npos);
		CHECK(ParseMmsf(R"({"MMSFManifest":true,"id":"A","version":"1","notifications":true,"notifications":"bad"})").problem.empty());
		CHECK(ParseMmsf(R"({"MMSFManifest":false,"MMSFManifest":true,"id":"A","version":"1"})").notOurs);
		const auto twiceKeyed = ParseMmsf(R"({"MMSFManifest":true,"id":"A","version":"1.0","version":"2.0","compatibility":[{"id":"IlluminatedCoreFramework",)"
										  R"("minimumVersion":"1.1","x":{"minimumVersion":"7"},"minimumVersion":"9"}],"compatibility":7})");
		CHECK(twiceKeyed.mmsf.has_value() && twiceKeyed.problem.empty());
		if (twiceKeyed.mmsf) {
			CHECK(twiceKeyed.mmsf->version == Version{ { 1, 0, 0 } } && twiceKeyed.mmsf->needsCore == Version{ { 1, 1, 0 } });
		}
		// a later copy of a key is passed over whole, whatever it holds, and the read goes on where it ends
		{
			const auto root = ManifestText::Detail::FirstKeyWins(
				R"({"a":[1,{"b":2,"b":3}],"a":{"c":[{"d":1},{"d":2}],"e":{"f":[[]]}},"g":[{"h":1,"h":{"i":[2]}}],"j":null})");
			// the whole value compared: a member a regression drops is a failed check, never a read of a missing key
			CHECK(root == ManifestText::Detail::json::parse(R"({"a":[1,{"b":2}],"g":[{"h":1}],"j":null})"));
		}
		// a NUL byte after a whole manifest is no end of the text: both readers refuse the file, and an escaped \u0000 in a string
		// is still read
		{
			const std::string nul = std::string(R"({"MMSFManifest":true,"id":"A","version":"1"})") + '\0' + R"(,"id":"B"})";
			CHECK(ManifestText::Detail::FirstKeyWins(nul).is_discarded() && ParseMmsf(nul).notOurs);
			const std::string moduleNul = std::string(R"({"format":2})") + '\0' + "x";
			CHECK(!Parse(moduleNul).problem.empty() && Parse(moduleNul).problem.find("not one { }") != std::string::npos);
			const auto escaped = ManifestText::Detail::FirstKeyWins(R"({"a":"x\u0000y"})");
			CHECK(escaped == ManifestText::Detail::json{ { "a", std::string("x\0y", 3) } });
		}
		// no JSON, two values, or text after the value: nothing is read
		for (const char* bad : { R"({"a":1)", R"({"a":1} {})", R"({"a":1}x)", R"({"a":,})", "" }) {
			CHECK(ManifestText::Detail::FirstKeyWins(bad).is_discarded());
		}
		// a root that is no { } is read as it is, and is no manifest
		CHECK(ManifestText::Detail::FirstKeyWins("[1,2]").is_array() && ParseMmsf("7").notOurs);
		// a long list of small { } (20,000 in 60 KB, under the file cap) is read whole and refused by its length. What it costs
		// (nlohmann's filter callback walked the list again at every }) is wall-clock time, which a busy PC can stretch, so the
		// reading is printed every run and checked only under --bench: ten times the list at most thirty times as long, where
		// its square would take a hundred, each the best of five reads
		{
			const auto list = [](std::size_t a_objects) {
				std::string text = R"({"MMSFManifest":true,"id":"A","version":"1","compatibility":[)";
				for (std::size_t i = 0; i < a_objects; ++i) {
					text += i ? ",{}" : "{}";
				}
				return text + "]}";
			};
			const auto bestMs = [](const std::string& a_text) {
				double best = 1e30;
				for (int run = 0; run < 5; ++run) {
					const auto start = std::chrono::steady_clock::now();
					const auto root = ManifestText::Detail::FirstKeyWins(a_text);
					const auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
					if (!root.is_object()) {
						return -1.0;
					}
					best = std::min(best, ms);
				}
				return best;
			};
			const auto shortList = list(2000);
			const auto longList = list(20000);
			CHECK(longList.size() < 64 * 1024 && ParseMmsf(longList).problem == "its \"compatibility\" is not a short list");
			const auto shortMs = bestMs(shortList);
			const auto longMs = bestMs(longList);
			CHECK(shortMs >= 0.0 && longMs >= 0.0);
			std::printf("timing: 2,000 { } read in %.3f ms, 20,000 in %.3f ms (best of five each)%s\n", shortMs, longMs,
				gBench ? "" : " - checked only under --bench");
			if (gBench) {
				CHECK(longMs < 30.0 * std::max(shortMs, 0.01));
			}
		}
		// a null maximumVersion is MMSF's empty optional: no maximum, nothing refused
		const auto nullMax = ParseMmsf(R"({"MMSFManifest":true,"id":"A","version":"1","notifications":false,"compatibility":[{"id":"IlluminatedCoreFramework",)"
									   R"("minimumVersion":"1.2","maximumVersion":null,"Required":true}]})");
		CHECK(nullMax.mmsf.has_value() && nullMax.problem.empty());
		if (nullMax.mmsf) {
			CHECK(nullMax.mmsf->needsCore == Version{ { 1, 2, 0 } } && !nullMax.mmsf->needsCoreMax.has_value());
		}
		// a range of one version is a range (MMSF reads both ends as inclusive)
		const auto oneVersion = ParseMmsf(MmsfText("A", "1.0", "1.2.0", "1.2"));
		CHECK(oneVersion.mmsf.has_value() && oneVersion.problem.empty() && oneVersion.mmsf->needsCoreMax == Version{ { 1, 2, 0 } });
		const auto longId = ParseMmsf(R"({"MMSFManifest":true,"id":"<an id of another mod, longer than any of ours and not plain at all - still MMSF's>","version":"1"})");
		CHECK(longId.mmsf.has_value() && longId.problem.empty());
		// an id is matched in any case, as MMSF keys it, and an id held twice is counted
		const auto all = MmsfList({ MmsfText("DynamicWards", "5.0"), MmsfText("dynamicwards", "5.1"), MmsfText("Other", "1") });
		CHECK(FindMmsf(all, "DYNAMICWARDS").count == 2 && FindMmsf(all, "Other").count == 1 && FindMmsf(all, "none").count == 0);
		// the file names MMSF takes: the extension exactly .json, the name ending settings.json in any case
		CHECK(MmsfName(L"IlluminatedSpellLightingNGsettings.json") && MmsfName(L"XSETTINGS.json") && MmsfName(L"settings.json"));
		CHECK(!MmsfName(L"Xsettings.JSON") && !MmsfName(L"Xsettings.Json") && !MmsfName(L"Xsetting.json") && !MmsfName(L"Xsettings.json.bak") &&
			  !MmsfName(L"ettings.json") && !MmsfName(L""));
	}

	void Judging()
	{
		const auto mod = ModuleText("illuminated", "IlluminatedSpellLightingNG");
		const auto own = [](std::string_view a_version, std::string_view a_lowest = "1.0", std::string_view a_max = {}) {
			return MmsfText("IlluminatedSpellLightingNG", a_version, a_lowest, a_max);
		};
		CHECK(JudgeText(mod, { own("4.0") }) == Verdict::kRuns);
		CHECK(JudgeText(mod, { own("4.1", "1.2", "1.2") }) == Verdict::kRuns);
		CHECK(JudgeText(ModuleText("arcane", "Arcane"), { MmsfText("Arcane", "1") }) == Verdict::kUnknownModule);
		CHECK(JudgeText(mod, {}) == Verdict::kNoMmsf);
		CHECK(JudgeText(mod, { MmsfText("SomeoneElse", "4.0") }) == Verdict::kNoMmsf);
		CHECK(JudgeText(mod, { own("4.0"), own("4.1") }) == Verdict::kMmsfTwice);
		CHECK(JudgeText(mod, { own("3.9") }) == Verdict::kDataTooOld);
		CHECK(JudgeText(mod, { own("4", "1.2.1") }) == Verdict::kCoreTooOld);
		CHECK(JudgeText(mod, { own("4", "1", "1.1.9") }) == Verdict::kCoreTooNew);
		CHECK(JudgeText(ModuleText("illuminated", "IlluminatedSpellLightingNG", R"(,"needs":["fading","object-lights"])"), { own("4") }) ==
			  Verdict::kNeedsMissing);
		// the MMSF id in any case, as MMSF matches it
		CHECK(JudgeText(ModuleText("illuminated", "illuminatedspelllightingng"), { own("4") }) == Verdict::kRuns);
		// the older data wins over every later test: the lowest data version is the no-in-between rule
		CHECK(JudgeText(ModuleText("wards", "DynamicWards"), { MmsfText("DynamicWards", "4.3", "9") }) == Verdict::kDataTooOld);
		// the mod's own manifest MMSF loads but the Core cannot judge by: that part stays off and says why; a second copy of it is
		// still a copy
		const std::string fourParts = R"({"MMSFManifest":true,"id":"IlluminatedSpellLightingNG","version":"4.0.0.1"})";
		CHECK(JudgeText(mod, { fourParts }) == Verdict::kMmsfUnusable);
		CHECK(JudgeText(mod, { fourParts, own("4.0") }) == Verdict::kMmsfTwice);
		// what MMSF's own box already tells the player, and what only the Core can
		CHECK(MmsfWarns(Verdict::kCoreTooOld) && MmsfWarns(Verdict::kCoreTooNew) && MmsfWarns(Verdict::kMmsfTwice));
		CHECK(!MmsfWarns(Verdict::kNoMmsf) && !MmsfWarns(Verdict::kDataTooOld) && !MmsfWarns(Verdict::kUnknownModule) &&
			  !MmsfWarns(Verdict::kNeedsMissing) && !MmsfWarns(Verdict::kRuns) && !MmsfWarns(Verdict::kMmsfUnusable));

		// MMSF says it only when it read what the Core read: the Core's own manifest there once at this version for a range, and
		// every copy of the mod's manifest clean (no byte order mark, nothing the Core could not read)
		const auto read = Parse(mod);
		CHECK(read.manifest.has_value());
		if (read.manifest) {
			const auto& m = *read.manifest;
			const auto  coreAt = [](std::string_view a_version) {
				return std::format(R"({{"MMSFManifest":true,"id":"IlluminatedCoreFramework","version":"{}"}})", a_version);
			};
			const auto withCore = MmsfList({ own("4", "1.3"), coreAt("1.2.0") });
			CHECK(CoreSeen(withCore, kCoreNow) && MmsfSays(m, withCore, Verdict::kCoreTooOld, kCoreNow));
			CHECK(!MmsfSays(m, withCore, Verdict::kDataTooOld, kCoreNow) && !MmsfSays(m, withCore, Verdict::kNoMmsf, kCoreNow));
			const auto noCoreFile = MmsfList({ own("4", "1.3") });
			CHECK(!CoreSeen(noCoreFile, kCoreNow) && !MmsfSays(m, noCoreFile, Verdict::kCoreTooOld, kCoreNow));
			const auto stale = MmsfList({ own("4", "1.3"), coreAt("1.1") });
			CHECK(!CoreSeen(stale, kCoreNow) && !MmsfSays(m, stale, Verdict::kCoreTooNew, kCoreNow));
			const auto coreTwice = MmsfList({ own("4", "1.3"), coreAt("1.2"), coreAt("1.2") });
			CHECK(!CoreSeen(coreTwice, kCoreNow));
			const auto coreMarked = MmsfList({ own("4", "1.3"), "\xEF\xBB\xBF" + coreAt("1.2") });
			CHECK(!CoreSeen(coreMarked, kCoreNow));
			const auto ownMarked = MmsfList({ "\xEF\xBB\xBF" + own("4", "1.3"), coreAt("1.2") });
			CHECK(!MmsfSays(m, ownMarked, Verdict::kCoreTooOld, kCoreNow));
			// a doubled id needs no Core manifest, only two clean copies
			CHECK(MmsfSays(m, MmsfList({ own("4"), own("4.1") }), Verdict::kMmsfTwice, kCoreNow));
			CHECK(!MmsfSays(m, MmsfList({ own("4"), fourParts }), Verdict::kMmsfTwice, kCoreNow));
		}
	}

	void Lines()
	{
		const auto line = [](const std::string& a_module, std::initializer_list<std::string> a_mmsf) {
			const auto read = Parse(a_module);
			const auto all = MmsfList(a_mmsf);
			return read.manifest ? Line(*read.manifest, all, Judge(*read.manifest, all, kKnown, kCoreNow, kFeatures), kKnown, kCoreNow, kFeatures) :
			                       std::string("?");
		};
		const auto lit = ModuleText("illuminated", "IlluminatedSpellLightingNG", R"(,"title":"Illuminated")");
		const auto own = [](std::string_view a_version, std::string_view a_lowest = "1", std::string_view a_max = {}, std::string_view a_notice = {}) {
			return MmsfText("IlluminatedSpellLightingNG", a_version, a_lowest, a_max, a_notice);
		};
		CHECK(line(lit, { own("4.0") }).empty());
		CHECK(line(lit, { own("3.9") }) ==
			  "Illuminated 3.9.0 is older than this Illuminated Core Framework runs (4.0.0 or newer). It stays off until it is updated.");
		CHECK(line(lit, { own("4", "1.3") }) ==
			  "Illuminated 4.0.0 needs Illuminated Core Framework 1.3.0 or newer; this is 1.2.0. It stays off until Illuminated Core Framework is updated.");
		// the mod's own MMSF line is used when the core is too old, and only then
		CHECK(line(lit, { own("4", "1.3", {}, "Its own line.") }) == "Its own line.");
		CHECK(line(lit, { own("3", "1", {}, "Its own line.") }) != "Its own line.");
		CHECK(line(lit, { own("4", "1", "1.1") }) ==
			  "Illuminated 4.0.0 was made for Illuminated Core Framework up to 1.1.0; this is 1.2.0. It stays off until it is updated.");
		CHECK(line(ModuleText("illuminated", "IlluminatedSpellLightingNG", R"(,"title":"Illuminated","needs":["object-lights"])"), { own("4") }) ==
			  "Illuminated 4.0.0 needs \"object-lights\", which this Illuminated Core Framework does not have. It stays off.");
		CHECK(line(ModuleText("arcane", "Arcane"), { MmsfText("Arcane", "1") }) ==
			  "arcane 1.0.0 names a part (\"arcane\") this Illuminated Core Framework does not have. It stays off.");
		CHECK(line(lit, {}) ==
			  "Illuminated is missing its MMSF settings file (the one with the id \"IlluminatedSpellLightingNG\"), or that file "
			  "could not be read. It stays off until the mod is installed again.");
		CHECK(line(lit, { own("4.0"), own("4.1") }) ==
			  "Two MMSF settings files name \"IlluminatedSpellLightingNG\": an old and a new copy of Illuminated. It stays off until one is removed.");
		const std::string unusable = R"({"MMSFManifest":true,"id":"IlluminatedSpellLightingNG","version":"4.0","compatibility":[7]})";
		CHECK(line(lit, { unusable }) ==
			  "Illuminated's MMSF settings file (the one with the id \"IlluminatedSpellLightingNG\") cannot be used: its \"compatibility\" holds an "
			  "entry that is not one { }. It stays off until the mod is updated or installed again.");
		// no line carries a personal word
		for (const auto& text : { line(lit, { own("3") }), line(ModuleText("x", "X"), { MmsfText("X", "1") }), line(lit, { own("4", "2") }), line(lit, {}),
				 line(lit, { own("4"), own("4") }), line(lit, { unusable }) }) {
			const auto shown = " " + text + " ";
			for (const char* word : { " you ", " your ", " I ", " my ", " he ", " she ", " they ", " them " }) {
				CHECK(shown.find(word) == std::string::npos);
			}
		}
	}

	void Switches()
	{
		using namespace SwitchesText;
		constexpr std::array<std::string_view, 3> kModules{ "illuminated", "wards", "creatures" };
		CHECK(OnOff("on") == true && OnOff("TRUE") == true && OnOff("Yes") == true && OnOff("1") == true);
		CHECK(OnOff("off") == false && OnOff("False") == false && OnOff("NO") == false && OnOff("0") == false);
		CHECK(!OnOff("").has_value() && !OnOff("maybe").has_value() && !OnOff("onn").has_value());
		// the way people edit a file: a mark, any case, spaces, notes; another section's lines are not ours
		const auto read = Parse("\xEF\xBB\xBF; a note\n[Other]\nwards = off\n[ modules ]\r\n  Illuminated = OFF ; mine\nWARDS=on\n# done\n", kModules);
		CHECK(read.problems.empty() && read.switches.size() == 2);
		CHECK(!IsOn(read, "illuminated") && IsOn(read, "wards") && IsOn(read, "creatures"));
		// nothing read: every part is on
		CHECK(IsOn(Parse("", kModules), "wards") && Parse("", kModules).problems.empty());
		// each line that cannot be used is named with its number, and the rest is still read
		const auto bad = Parse("[Modules]\nwards\narcane = on\ncreatures = perhaps\nwards = off\nwards = on\n", kModules);
		CHECK(bad.problems.size() == 3 && bad.switches.size() == 1 && !IsOn(bad, "wards") && IsOn(bad, "creatures"));
		CHECK(ItemAt(bad.problems, 0) == "line 2: no = on this line" && ItemAt(bad.problems, 1) == "line 4: creatures is neither on nor off; it stays on");
		CHECK(ItemAt(bad.problems, 2) == "line 6: wards is written twice; the first stays");
		// a well-formed line for a part this core does not have is a note, never a problem: it is kept (below), so a problem would
		// put the box up at every start with nothing in the menu to clear it
		CHECK(bad.notes == std::vector<std::string>{ "line 3: no part of this name in this version; its switch is kept for a version that has it" });
		// what is written reads back the same
		constexpr std::array<std::pair<std::string_view, bool>, 3> kSaved{ { { "illuminated", true }, { "wards", false }, { "creatures", true } } };
		const auto                                                 text = Text(kSaved);
		const auto                                                 back = Parse(text, kModules);
		CHECK(back.problems.empty() && back.switches.size() == 3 && IsOn(back, "illuminated") && !IsOn(back, "wards") && IsOn(back, "creatures"));
		CHECK(text.find('\t') == std::string::npos && text.find("you") == std::string::npos);
		// the mods that named themselves: their own section, any name, any case; the parts' section never reads it and the other way
		const auto users = ParseUsers("[Modules]\nwards = off\n[ mods ]\n  Glow Plus = OFF ; theirs\nother mod=on\nGLOW PLUS = on\nbroken\nx = maybe\n = on\n");
		CHECK(users.switches.size() == 2 && !IsOn(users, "glow plus") && !IsOn(users, " Glow Plus ") && IsOn(users, "Other Mod") && IsOn(users, "unknown"));
		CHECK(users.problems.size() == 4 && ItemAt(users.problems, 0) == "line 6: GLOW PLUS is written twice; the first stays");
		CHECK(ItemAt(users.problems, 1) == "line 7: no = on this line" && ItemAt(users.problems, 2) == "line 8: x is neither on nor off; it stays on");
		CHECK(ItemAt(users.problems, 3) == "line 9: no mod's name before the =");
		CHECK(Parse("[Mods]\nwards = off\n", kModules).problems.empty() && IsOn(Parse("[Mods]\nwards = off\n", kModules), "wards"));
		// both sections written read back the same; no [Mods] section while no mod named itself
		const std::array<std::pair<std::string, bool>, 2> kUsers{ { { "Glow Plus", false }, { "Other Mod", true } } };
		const auto                                        both = Text(kSaved, kUsers);
		const auto                                        backUsers = ParseUsers(both);
		CHECK(backUsers.problems.empty() && backUsers.switches.size() == 2 && !IsOn(backUsers, "Glow Plus") && IsOn(backUsers, "Other Mod"));
		CHECK(Parse(both, kModules).problems.empty() && !IsOn(Parse(both, kModules), "wards") && text.find("[Mods]") == std::string::npos);
		CHECK(ParseUsers("").switches.empty() && ParseUsers(text).switches.empty() && both.find("you") == std::string::npos);
		// a part this core does not have (a newer or older core's, one typed ahead of its mod): named in a note, and its switch kept
		// as written, once, so a save writes it back - a later core that has the part finds the player's switch. A second line for
		// it, or one that is no on / off, is a problem and is not kept (a save then drops it, so it never names itself for good)
		const auto ahead = Parse("[Modules]\nwards = off\nLanterns = off\nlanterns = on\nghost = maybe\n = on\n", kModules);
		CHECK(ahead.problems.size() == 3 && ahead.notes.size() == 1 && ahead.others.size() == 1 &&
			  ItemAt(ahead.others, 0) == std::pair<std::string, bool>{ "Lanterns", false });
		CHECK(bad.others.size() == 1 && ItemAt(bad.others, 0) == std::pair<std::string, bool>{ "arcane", true } && read.others.empty() && read.notes.empty());
		const auto kept = Text(kSaved, kUsers, ahead.others);
		const auto keptBack = Parse(kept, kModules);
		CHECK(keptBack.switches.size() == 3 && !IsOn(keptBack, "wards") && keptBack.others == ahead.others && keptBack.problems.empty() &&
			  keptBack.notes.size() == 1);
		constexpr std::array<std::string_view, 4> kLater{ "illuminated", "wards", "creatures", "lanterns" };
		CHECK(!IsOn(Parse(kept, kLater), "lanterns") && Parse(kept, kLater).others.empty() && ParseUsers(kept).switches.size() == 2);
	}

	void Surveys()
	{
		using namespace SurveyText;
		constexpr std::array<Known, 4> kParts{ { { "illuminated", Version{ { 4, 0, 0 } }, true }, { "relight", Version{ { 5, 0, 0 } }, true },
			{ "wards", Version{ { 5, 0, 0 } }, false }, { "creatures", Version{ { 2, 0, 0 } }, false } } };
		// each mod's module file names its MMSF manifest "<module>-mod"
		const auto manifest = [](std::string_view a_module, std::string_view a_title) {
			return ModuleText(a_module, std::string(a_module) + "-mod", std::format(R"(,"title":"{}")", a_title));
		};
		const auto mmsf = [](std::string_view a_module, std::string_view a_version) { return MmsfText(std::string(a_module) + "-mod", a_version); };
		const auto look = [&](std::span<const File> a_files, std::span<const Mmsf> a_mmsf, std::string_view a_switches = {}, std::span<const Old> a_old = {}) {
			return Look({ a_files, a_switches, kParts, kCoreNow, kFeatures, a_old, false, 0, false, a_mmsf });
		};
		const auto state = [](const Survey& a_survey, std::string_view a_module) {
			const auto it = std::ranges::find(a_survey.rows, a_module, &Row::module);
			return it == a_survey.rows.end() ? State::kStaysOff : it->state;
		};
		// a mod's row, or an empty one when the survey holds none: a missing row fails its check instead of being read
		const auto row = [](const Survey& a_survey, std::string_view a_module) -> const Row& {
			static const Row kNone{};
			const auto       it = std::ranges::find(a_survey.rows, a_module, &Row::module);
			return it == a_survey.rows.end() ? kNone : *it;
		};
		// the core's own MMSF manifest at the version it runs, as core release.py ships it: MMSF measures every range against it
		const auto coreAt = [](std::string_view a_version) {
			return std::format(R"({{"MMSFManifest":true,"id":"IlluminatedCoreFramework","version":"{}"}})", a_version);
		};
		const auto coreOwn = coreAt("1.2.0");
		// every mod's MMSF manifest at the version this core runs
		const auto versions =
			MmsfList({ mmsf("illuminated", "4.0"), mmsf("relight", "5.0"), mmsf("wards", "5.0"), mmsf("creatures", "2.0"), coreOwn });

		// nothing installed: no row, no line, no box, every part's switch on
		const auto none = look({}, versions);
		CHECK(none.rows.empty() && none.problems.empty() && BoxText(none, Menu::kLoaded).empty() && Awake(none, kParts).empty());
		// SKSE Menu Framework is required (his 1175), but a missing requirement is never a box (his rule of 2026-12-02): with nothing
		// else to say there is no box at all, and the log names it (Kernel.cpp Look)
		CHECK(BoxText(none, Menu::kMissing).empty());
		CHECK(none.switches.size() == 4 && std::ranges::all_of(none.switches, [](const auto& a_s) { return a_s.second; }));

		// two mods, whatever order the folder gives them: the parts' order, both run, each shown with its MMSF version
		const std::vector<File> two{ { "wards.json", manifest("wards", "Dynamic Wards") },
			{ "illuminated.json", manifest("illuminated", "Illuminated - Spell Lighting NG") } };
		const auto              both = look(two, versions);
		CHECK(both.rows.size() == 2 && ItemAt(both.rows, 0).module == "illuminated" && ItemAt(both.rows, 1).module == "wards");
		CHECK(both.problems.empty() && both.boxLines.empty() && BoxText(both, Menu::kLoaded).empty());
		CHECK(Awake(both, kParts) == std::vector<std::string_view>{ "illuminated", "wards" });
		CHECK(ItemAt(both.rows, 0).known && ItemAt(both.rows, 0).title == "Illuminated - Spell Lighting NG" &&
			  ItemAt(both.rows, 0).dataVersion == Version{ { 4, 0, 0 } });
		CHECK(Named(row(both, "wards")) == "Dynamic Wards 5.0.0");

		// a part switched off in the file is no problem: it is off, and its switch reads off
		const auto off = look(two, versions, "[Modules]\nwards = off\n");
		CHECK(state(off, "wards") == State::kSwitchedOff && state(off, "illuminated") == State::kRuns && off.problems.empty());
		CHECK(Awake(off, kParts) == std::vector<std::string_view>{ "illuminated" });
		CHECK(ItemAt(off.switches, 2) == std::pair<std::string_view, bool>{ "wards", false } && ItemAt(off.switches, 0).second);
		// a switch kept for a part this core does not have: on the page and in the log, never in the box (a save writes it back)
		const auto keptLine = look(two, versions, "[Modules]\nlanterns = off\n");
		CHECK(keptLine.problems.size() == 1 && keptLine.boxLines.empty() && BoxText(keptLine, Menu::kLoaded).empty() &&
			  ItemAt(keptLine.problems, 0).starts_with("Settings.ini, line 2: no part of this name in this version"));

		// the two lighting mods together: neither runs, one line names both, the other parts run
		const std::vector<File> lit{ { "relight.json", manifest("relight", "RELight - Spell Lighting NG") },
			{ "illuminated.json", manifest("illuminated", "Illuminated - Spell Lighting NG") }, { "wards.json", manifest("wards", "Dynamic Wards") } };
		const auto              clash = look(lit, versions);
		CHECK(state(clash, "illuminated") == State::kStaysOff && state(clash, "relight") == State::kStaysOff && state(clash, "wards") == State::kRuns);
		CHECK(clash.problems.size() == 1 && ItemAt(clash.problems, 0) ==
												"Illuminated - Spell Lighting NG and RELight - Spell Lighting NG are both installed. Both light the same "
												"spells, so neither runs. One of the two has to be removed.");
		CHECK(clash.boxLines == clash.problems);
		// switching one of the two off does not lift it: the files both mods' light frameworks read are still both installed
		CHECK(state(look(lit, versions, "[Modules]\nrelight = off\n"), "illuminated") == State::kStaysOff);

		// one mod's module file installed twice (an old and a new copy): that part stays off, said once
		const std::vector<File> twice{ { "wards.json", manifest("wards", "Dynamic Wards") }, { "wards old.json", manifest("wards", "Dynamic Wards") },
			{ "creatures.json", manifest("creatures", "Illuminated - Creature Lighting NG") } };
		const auto              dup = look(twice, versions);
		CHECK(dup.rows.size() == 3 && state(dup, "wards") == State::kStaysOff && state(dup, "creatures") == State::kRuns);
		CHECK(dup.problems.size() == 1 && ItemAt(dup.problems, 0).find("\"wards\"") != std::string::npos);
		// both rows of that part are marked, so neither carries a switch; the other mod's row is not
		CHECK(std::ranges::count(dup.rows, true, &Row::twice) == 2 && row(dup, "creatures").module == "creatures" && !row(dup, "creatures").twice);

		// data older than this core runs, a part this core does not have, a broken file, a file that could not be read
		const std::vector<File> bad{ { "wards.json", manifest("wards", "Dynamic Wards") }, { "arcane.json", manifest("arcane", "Arcane Overdrive") },
			{ "broken.json", "{" }, { "locked.json", std::nullopt }, { std::string("bad\x01name.json"), "[]" },
			{ "creatures.json", manifest("creatures", "Illuminated - Creature Lighting NG") } };
		const auto              older = MmsfList({ mmsf("wards", "4.3"), mmsf("arcane", "1.0"), mmsf("creatures", "2.0"), coreOwn });
		const auto              mixed = look(bad, older, "[Modules]\ncreatures = perhaps\n");
		CHECK(mixed.rows.size() == 3 && state(mixed, "wards") == State::kStaysOff && state(mixed, "arcane") == State::kStaysOff);
		CHECK(state(mixed, "creatures") == State::kRuns && Awake(mixed, kParts) == std::vector<std::string_view>{ "creatures" });
		CHECK(mixed.problems.size() == 6 && mixed.boxLines == mixed.problems);
		// a part this core does not have carries no switch
		CHECK(row(mixed, "arcane").module == "arcane" && !row(mixed, "arcane").known);
		const auto has = [&](std::string_view a_text) {
			return std::ranges::any_of(mixed.problems, [&](const std::string& a_line) { return a_line.find(a_text) != std::string::npos; });
		};
		CHECK(has("Dynamic Wards 4.3.0 is older than this Illuminated Core Framework runs (5.0.0 or newer)"));
		CHECK(has("Arcane Overdrive 1.0.0 names a part (\"arcane\")"));
		CHECK(has("\"broken.json\" is left out: the file is not one { } of settings."));
		CHECK(has("\"locked.json\" could not be read. It is left out."));
		CHECK(has("A file in the Modules folder is left out"));
		CHECK(has("Settings.ini, line 2: creatures is neither on nor off; it stays on."));

		// what MMSF's own box already says - a range of the Core not met, an MMSF id held twice - is on the page and in the log,
		// never in the Core's box; the part stays off all the same
		const auto ranges = MmsfList({ MmsfText("illuminated-mod", "4.0", "1.3"), mmsf("wards", "5.0"), mmsf("wards", "5.0"), coreOwn });
		const auto told = look(two, ranges);
		CHECK(state(told, "illuminated") == State::kStaysOff && state(told, "wards") == State::kStaysOff && told.problems.size() == 2);
		CHECK(told.boxLines.empty() && BoxText(told, Menu::kLoaded).empty());
		// a mod's own MMSF manifest missing is what MMSF cannot see: in the box, and the row is shown by its title alone
		const auto missing = look(two, MmsfList({ mmsf("wards", "5.0"), coreOwn }));
		CHECK(state(missing, "illuminated") == State::kStaysOff && state(missing, "wards") == State::kRuns && missing.problems.size() == 1);
		CHECK(missing.boxLines == missing.problems && !row(missing, "illuminated").dataVersion.has_value());
		CHECK(Named(row(missing, "illuminated")) == "Illuminated - Spell Lighting NG");
		// the core's own MMSF manifest missing: MMSF cannot check the mods that need the core, so the page and the log say it once -
		// never the box, a required file of the core's own (his rule of 2026-12-02); the parts the core judged in order still run
		const auto noCoreFile = look(two, MmsfList({ mmsf("illuminated", "4.0"), mmsf("wards", "5.0") }));
		CHECK(noCoreFile.problems.size() == 1 && noCoreFile.boxLines.empty() && BoxText(noCoreFile, Menu::kLoaded).empty() &&
			  state(noCoreFile, "illuminated") == State::kRuns &&
			  ItemAt(noCoreFile.problems, 0) ==
				  "Illuminated Core Framework's own MMSF settings file (IlluminatedCoreFrameworksettings.json) is missing, so MMSF cannot check "
				  "the mods that need it. Install Illuminated Core Framework again.");
		// held from another version (or twice, or with a byte order mark): MMSF measures against the wrong core, so its range lines
		// are no longer its to say - the range line in the box, the core's own file named on the page and in the log only
		const auto staleCore = look(two, MmsfList({ MmsfText("illuminated-mod", "4.0", "1.3"), mmsf("wards", "5.0"), coreAt("1.1") }));
		CHECK(staleCore.problems.size() == 2 && staleCore.boxLines.size() == 1 && ItemAt(staleCore.boxLines, 0) == ItemAt(staleCore.problems, 1) &&
			  state(staleCore, "illuminated") == State::kStaysOff &&
			  ItemAt(staleCore.problems, 0).starts_with("Illuminated Core Framework's own MMSF settings file does not match this Illuminated Core "
														"Framework (1.2.0)"));
		for (const auto& doubtful : { MmsfList({ mmsf("illuminated", "4.0"), mmsf("wards", "5.0"), coreOwn, coreOwn }),
				 MmsfList({ mmsf("illuminated", "4.0"), mmsf("wards", "5.0"), "\xEF\xBB\xBF" + coreOwn }),
				 MmsfList({ mmsf("illuminated", "4.0"), mmsf("wards", "5.0"), R"({"notifications":"bad",)" + coreOwn.substr(1) }) }) {
			const auto doubt = look(two, doubtful);
			CHECK(doubt.problems.size() == 1 && doubt.boxLines.empty() && ItemAt(doubt.problems, 0).find("does not match") != std::string::npos);
		}
		// a mod's own manifest with a byte order mark: MMSF may never have read it, so its range line goes in the box
		const auto markedOwn = look(two, MmsfList({ "\xEF\xBB\xBF" + MmsfText("illuminated-mod", "4.0", "1.3"), mmsf("wards", "5.0"), coreOwn }));
		CHECK(markedOwn.problems.size() == 1 && markedOwn.boxLines == markedOwn.problems && state(markedOwn, "illuminated") == State::kStaysOff);
		// a mod's own manifest MMSF loads and the core cannot judge by: that part stays off, the box says why, its row has no version
		const auto unusable = look(two, MmsfList({ R"({"MMSFManifest":true,"id":"illuminated-mod","version":"4.0.0.1"})", mmsf("wards", "5.0"), coreOwn }));
		CHECK(state(unusable, "illuminated") == State::kStaysOff && state(unusable, "wards") == State::kRuns && unusable.problems.size() == 1);
		CHECK(unusable.boxLines == unusable.problems && !row(unusable, "illuminated").dataVersion.has_value() &&
			  ItemAt(unusable.problems, 0).starts_with("Illuminated - Spell Lighting NG's MMSF settings file (the one with the id \"illuminated-mod\") "
													   "cannot be used: its \"version\" is not a version such as 1.0.0"));
		// a mod's own manifest MMSF skips whole for a field of the wrong kind: MMSF warns about nothing in it, so the box says why
		const auto wrongKind = look(two, MmsfList({ R"({"notifications":"bad",)" + MmsfText("illuminated-mod", "4.0", "1.0").substr(1), mmsf("wards", "5.0"), coreOwn }));
		CHECK(state(wrongKind, "illuminated") == State::kStaysOff && state(wrongKind, "wards") == State::kRuns && wrongKind.problems.size() == 1);
		CHECK(wrongKind.boxLines == wrongKind.problems && !row(wrongKind, "illuminated").dataVersion.has_value() &&
			  ItemAt(wrongKind.problems, 0).find("cannot be used: its \"notifications\" holds a value of another kind") != std::string::npos);
		// a box line and a page line of one start keep one order: the box's lines are the page's lines less MMSF's
		const auto inOrder = [](const std::vector<std::string>& a_all, const std::vector<std::string>& a_part) {
			auto it = a_all.begin();
			for (const auto& line : a_part) {
				it = std::find(it, a_all.end(), line);
				if (it == a_all.end()) {
					return false;
				}
				++it;
			}
			return true;
		};
		const auto some = look(bad, ranges);
		CHECK(some.boxLines.size() < some.problems.size() && !some.boxLines.empty() && inOrder(some.problems, some.boxLines));
		// MMSF itself not loaded: its box never shows, so the lines it would have said go in the core's; the line naming the missing
		// requirement is on the page and in the log only (his rule of 2026-12-02)
		const auto noMmsf = Look({ two, {}, kParts, kCoreNow, kFeatures, {}, false, 0, false, ranges, false, false });
		CHECK(noMmsf.problems.size() == 3 && noMmsf.boxLines.size() == 2 && ItemAt(noMmsf.boxLines, 0) == ItemAt(noMmsf.problems, 1) &&
			  ItemAt(noMmsf.boxLines, 1) == ItemAt(noMmsf.problems, 2) &&
			  ItemAt(noMmsf.problems, 0) ==
				  "Mini's Micro-Systems Framework (MMSF) is not loaded. Illuminated Core Framework needs it: install it, then start the game again.");
		CHECK(state(noMmsf, "illuminated") == State::kStaysOff && state(noMmsf, "wards") == State::kStaysOff);
		// a mod whose manifests are all in order still runs without it, and the page names the requirement - no box
		const auto plain = Look({ two, {}, kParts, kCoreNow, kFeatures, {}, false, 0, false, versions, false, false });
		CHECK(plain.problems.size() == 1 && plain.boxLines.empty() && BoxText(plain, Menu::kLoaded).empty() && state(plain, "illuminated") == State::kRuns &&
			  ItemAt(plain.problems, 0).starts_with("Mini's Micro-Systems Framework (MMSF) is not loaded."));
		// with no mod of the core's installed, MMSF missing is no concern of the core's
		CHECK(Look({ {}, {}, kParts, kCoreNow, kFeatures, {}, false, 0, false, {}, false, false }).problems.empty());
		// a mod whose only module file is broken is still installed: MMSF missing is named beside the broken file, and with MMSF
		// running the core's own MMSF file missing is named too
		{
			const std::vector<File> brokenOnly{ { "broken.json", "{" } };
			const auto              noMmsfBroken = Look({ brokenOnly, {}, kParts, kCoreNow, kFeatures, {}, false, 0, false, {}, false, false });
			CHECK(noMmsfBroken.problems.size() == 2 && noMmsfBroken.rows.empty() &&
				  std::ranges::count_if(noMmsfBroken.problems, [](const std::string& a_l) { return a_l.starts_with("Mini's Micro-Systems Framework (MMSF) is not loaded."); }) == 1 &&
				  std::ranges::count(noMmsfBroken.problems, std::string("\"broken.json\" is left out: the file is not one { } of settings.")) == 1);
			const auto ownMissing = Look({ brokenOnly, {}, kParts, kCoreNow, kFeatures, {}, false, 0, false, {}, false, true });
			CHECK(std::ranges::count_if(ownMissing.problems, [](const std::string& a_l) { return a_l.find("own MMSF settings file") != std::string::npos; }) == 1);
		}

		// a version from before the core: its plugin still loaded keeps that part off; its data alone is named
		constexpr std::array<Old, 2> kOld{ { { "wards", "Dynamic Wards", "DynamicWards.dll", true },
			{ "illuminated", "Illuminated - Spell Lighting NG", "Illuminated.ini", false } } };
		// (beside new data of the same mod, old files alone are an update's leftovers: not named, and the part runs)
		const auto old = look(two, versions, {}, kOld);
		CHECK(state(old, "wards") == State::kStaysOff && state(old, "illuminated") == State::kRuns && old.problems.size() == 1);
		CHECK(ItemAt(old.problems, 0) ==
			  "A version of Dynamic Wards from before Illuminated Core Framework is still installed and keeps running (\"DynamicWards.dll\"). "
			  "Its part of Illuminated Core Framework stays off until that version is removed.");
		// the old versions alone, with no new data: both named
		const auto alone = look({}, {}, {}, kOld);
		CHECK(alone.problems.size() == 2 && alone.rows.empty());
		CHECK(ItemAt(alone.problems, 1) ==
			  "Files of Illuminated - Spell Lighting NG from a version before Illuminated Core Framework are installed (\"Illuminated.ini\"). "
			  "That version does not run with Illuminated Core Framework: it has to be updated or removed.");

		// the box: the first lines in full, the rest counted, where the whole list is; every line plain and free of personal words
		const auto box = BoxText(mixed, Menu::kLoaded, 2);
		CHECK(box.starts_with("Illuminated Core Framework\n\n- ") && box.find("And 4 more.") != std::string::npos);
		CHECK(box.ends_with("The whole list is on the Problems found page of the menu and in IlluminatedCore.log."));
		CHECK(BoxText(clash, Menu::kLoaded).find("And ") == std::string::npos);
		// without the menu framework: no line of its own (a missing requirement, the log's), the survey's lines, only the log pointed at
		const auto bare = BoxText(mixed, Menu::kMissing, 2);
		CHECK(bare.starts_with("Illuminated Core Framework\n\n- ") && bare.find(kNoMenu) == std::string::npos && bare.find("And 4 more.") != std::string::npos);
		CHECK(bare.ends_with("\n\nThe whole list is in IlluminatedCore.log.") && bare.find("Problems found") == std::string::npos);
		// Skyrim VR, where it has no version: no line of its own, nothing at all with nothing else to say, the log pointed at
		const auto vr = BoxText(mixed, Menu::kNoneOnVr, 2);
		CHECK(BoxText(none, Menu::kNoneOnVr).empty() && vr.find(kNoMenu) == std::string::npos && vr.starts_with("Illuminated Core Framework\n\n- "));
		CHECK(vr.ends_with("\n\nThe whole list is in IlluminatedCore.log.") && vr.find("And 4 more.") != std::string::npos);
		CHECK(MenuWord(Menu::kLoaded) == "loaded" && MenuWord(Menu::kMissing) == "missing" && MenuWord(Menu::kNoneOnVr) == "none on VR");
		const std::vector<std::string> menuLine{ std::string(kNoMenu) };
		for (const auto* lines : { &clash.problems, &dup.problems, &mixed.problems, &old.problems, &alone.problems, &told.problems,
				 &missing.problems, &noMmsf.problems, &plain.problems, &menuLine, &noCoreFile.problems, &staleCore.problems, &unusable.problems }) {
			for (const auto& line : *lines) {
				const auto shown = " " + line + " ";
				CHECK(std::ranges::all_of(line, [](char a_c) { return a_c >= ' ' && a_c <= '~'; }) && line.size() <= 320);
				for (const char* word : { " you ", " your ", " I ", " my ", " he ", " she ", " they ", " them " }) {
					CHECK(shown.find(word) == std::string::npos);
				}
			}
		}

		// a Settings.ini that is there and cannot be read, and a folder with more files than a start reads: both said, and the
		// survey carries the mark that keeps the file from being written over
		const auto unread = Look({ two, {}, kParts, kCoreNow, kFeatures, {}, true, 3, false, versions });
		CHECK(unread.switchesUnread && !both.switchesUnread && unread.problems.size() == 2 && state(unread, "wards") == State::kRuns);
		CHECK(ItemAt(unread.problems, 0) == "The Modules folder holds more files than are read at a start: 3 left unread.");
		CHECK(ItemAt(unread.problems, 1) == "Settings.ini could not be read, so every switch counts as on. The file is left as it is until it can be read.");
		// a Modules folder whose listing stopped on an error: what was reached still runs, and one line says what to do
		const auto cut = Look({ two, {}, kParts, kCoreNow, kFeatures, {}, false, 0, true, versions });
		CHECK(cut.problems.size() == 1 && state(cut, "wards") == State::kRuns && state(cut, "illuminated") == State::kRuns);
		CHECK(ItemAt(cut.problems, 0).starts_with("The Modules folder (SKSE\\Plugins\\IlluminatedCore\\Modules) could not be read to its end") &&
			  ItemAt(cut.problems, 0).ends_with("Check that the folder can be opened, then start the game again."));
		// an SKSE\Plugins folder whose listing stopped on an error: said, and in the box
		const auto pluginsCut = Look({ two, {}, kParts, kCoreNow, kFeatures, {}, false, 0, false, versions, true });
		CHECK(pluginsCut.problems.size() == 1 && pluginsCut.boxLines.size() == 1 &&
			  ItemAt(pluginsCut.problems, 0).starts_with("The SKSE\\Plugins folder could not be read to its end"));
		// more MMSF manifests than a start reads: said with the count, and in the box (a mod's own may be among those left)
		const auto pluginsFull = Look({ two, {}, kParts, kCoreNow, kFeatures, {}, false, 0, false, versions, false, true, 7 });
		// the core's own manifest not found in a folder read only in part is not called missing: the unread folder's line says it
		const auto someMods = MmsfList({ mmsf("illuminated", "4.0"), mmsf("wards", "5.0") });
		for (const auto& partRead : { Look({ two, {}, kParts, kCoreNow, kFeatures, {}, false, 0, false, someMods, true }),
				 Look({ two, {}, kParts, kCoreNow, kFeatures, {}, false, 0, false, someMods, false, true, 2 }) }) {
			CHECK(partRead.problems.size() == 1 && ItemAt(partRead.problems, 0).starts_with("The SKSE\\Plugins folder") &&
				  state(partRead, "illuminated") == State::kRuns);
		}
		CHECK(pluginsFull.problems.size() == 1 && pluginsFull.boxLines.size() == 1 &&
			  ItemAt(pluginsFull.problems, 0).starts_with("The SKSE\\Plugins folder holds more MMSF settings files than are read at a start: 7 left unread"));
		// files found with none usable is told apart from nothing installed: an unread Settings.ini alone is no file found
		CHECK(cut.filesFound && unread.filesFound && !Look({ {}, {}, kParts, kCoreNow, kFeatures, {}, true, 0, false }).filesFound);
		// a look that failed: no row, one line, a box, and never the "nothing installed" reading
		CHECK(Failed().rows.empty() && Failed().filesFound && Failed().problems.size() == 1 && Failed().boxLines.size() == 1 && !BoxText(Failed(), Menu::kLoaded).empty());
		// with no mod reached at all the box still says so
		CHECK(!BoxText(Look({ {}, {}, kParts, kCoreNow, kFeatures, {}, false, 0, true }), Menu::kLoaded).empty());
		// the box holds its first line always and a further line only while the lines fit its room
		Survey longOnes;
		longOnes.boxLines.assign(5, std::string(250, 'x'));
		CHECK(BoxText(longOnes, Menu::kLoaded).find("And 3 more.") != std::string::npos);
		longOnes.boxLines.assign(2, std::string(900, 'x'));
		CHECK(BoxText(longOnes, Menu::kLoaded).find("And 1 more.") != std::string::npos);
		longOnes.boxLines.assign(7, std::string(20, 'x'));
		CHECK(BoxText(longOnes, Menu::kLoaded).find("And 2 more.") != std::string::npos);
		// a missing menu framework adds no line (the log's): the same lines are shown with it
		CHECK(BoxText(longOnes, Menu::kMissing).find("And 2 more.") != std::string::npos);

		// many files, all hostile: nothing throws, every one is named
		std::vector<File> flood;
		for (int i = 0; i < 300; ++i) {
			flood.push_back({ std::format("f{}.json", i), i % 3 == 0 ? std::optional<std::string>() : std::string(static_cast<std::size_t>(i), '[') });
		}
		CHECK(look(flood, versions).problems.size() == 300 && look(flood, versions).rows.empty());
	}

	// what the core audit found in the readers, each as it reads now
	void AuditFixes()
	{
		// a part's id in any case, as Settings.ini reads its key (C13)
		const auto upper = Parse(ModuleText("Wards", "DynamicWards"));
		CHECK(upper.manifest.has_value() && upper.manifest->module == "wards" && upper.manifest->title == "Wards");
		const auto wards = MmsfList({ MmsfText("DynamicWards", "5") });
		CHECK(upper.manifest && Judge(*upper.manifest, wards, kKnown, kCoreNow, kFeatures) == Verdict::kRuns);
		// 2 and 2.0 are one format; any other number is not this format (C14)
		CHECK(Parse(R"({"format":2.0,"module":"wards","mmsf":"DynamicWards"})").manifest.has_value());
		CHECK(!Parse(R"({"format":2.5,"module":"wards","mmsf":"DynamicWards"})").manifest.has_value());
		CHECK(!Parse(R"({"format":1.0,"module":"wards","mmsf":"DynamicWards"})").manifest.has_value());
		// a Settings.ini saved as UTF-16 (Notepad's "Unicode") is told apart from one with no line: the kernel then counts it as a
		// file that could not be read, says so, and never writes over it (C22)
		std::string wide = "\xFF\xFE";
		for (const char c : std::string_view("[Modules]\r\nwards = off\r\n")) {
			wide += c;
			wide += '\0';
		}
		CHECK(SwitchesText::Wide(wide) && SwitchesText::Wide(std::string_view("\xFE\xFF\0[", 4)) && SwitchesText::Wide(std::string_view("a\0b", 3)));
		CHECK(!SwitchesText::Wide("[Modules]\nwards = off\n") && !SwitchesText::Wide("\xEF\xBB\xBF[Modules]\n") && !SwitchesText::Wide(""));
	}

	void Twice()
	{
		std::vector<Manifest> all(3);
		all[0].module = "illuminated";
		all[1].module = "wards";
		all[2].module = "illuminated";
		const auto twice = Duplicates(all);
		CHECK(twice.size() == 1 && twice[0] == "illuminated");
		all[2].module = "creatures";
		CHECK(Duplicates(all).empty());
		CHECK(Duplicates({}).empty());
	}

	// the module file and MMSF manifest each folding mod will ship (DraftedManifests.h, written with the drafts in one run), read
	// by the Core's own readers: each parses whole, names its own part and MMSF id, holds its Core version and the Core's range
	// 1.0.0 to 1.99.99 with a plain notice, and runs on a Core inside that range and on none outside it
	void Drafted()
	{
		using DraftedManifests::kDrafts;
		CHECK(!kDrafts.empty());
		std::vector<Mmsf>     all;
		std::vector<Manifest> modules;
		std::vector<Known>    known;
		for (const auto& draft : kDrafts) {
			const auto module = Parse(draft.moduleText);
			CHECK(module.manifest.has_value() && module.problem.empty());
			const auto own = ParseMmsf(draft.manifestText);
			CHECK(own.mmsf.has_value() && own.problem.empty() && !own.notOurs);
			const auto version = ParseVersion(draft.version);
			CHECK(version.has_value());
			if (!module.manifest || !own.mmsf || !version) {
				std::printf("     the draft that failed: %.*s\n", static_cast<int>(draft.folder.size()), draft.folder.data());
				continue;
			}
			const auto& m = *module.manifest;
			CHECK(m.module == draft.part && m.title == draft.title && m.mmsf == draft.mmsf && m.needs.empty());
			const auto& v = *own.mmsf;
			CHECK(v.id == draft.mmsf && v.version == *version);
			CHECK(v.needsCore == Version{ { 1, 0, 0 } } && v.needsCoreMax == Version{ { 1, 99, 99 } });
			CHECK(!v.notice.empty() && Plain(v.notice, 200) && v.notice.find(draft.title) == 0);
			modules.push_back(m);
			all.push_back(v);
			known.push_back({ draft.part, *version, draft.part == "illuminated" || draft.part == "relight" });
		}
		CHECK(modules.size() == kDrafts.size() && Duplicates(modules).empty());
		for (const auto& m : modules) {
			// every draft's MMSF id is its own: no two mods share one (MMSF keys them in any case)
			CHECK(FindMmsf(all, m.mmsf).count == 1);
			CHECK(Judge(m, all, known, Version{ { 1, 0, 0 } }, {}) == Verdict::kRuns);
			CHECK(Judge(m, all, known, Version{ { 1, 99, 99 } }, {}) == Verdict::kRuns);
			CHECK(Judge(m, all, known, Version{ { 2, 0, 0 } }, {}) == Verdict::kCoreTooNew);
			CHECK(Judge(m, all, known, Version{ { 0, 9, 0 } }, {}) == Verdict::kCoreTooOld);
		}
	}
}

int main(int a_argc, char** a_argv)
{
	gBench = std::span(a_argv, static_cast<std::size_t>(a_argc)).size() > 1 && std::string_view(a_argv[1]) == "--bench";
	Versions();
	Reading();
	MmsfReading();
	Judging();
	Lines();
	Twice();
	Drafted();
	AuditFixes();
	Switches();
	Surveys();
	// the kernel's own check sets that live beside their subjects: the shared hook, the dimmer's keys, the composer, the moments,
	// the object-light library
	// each set against its own floor: a set cut short is caught even when another set ran more checks than it names
	RunSet(HookDispatchChecks::Run, HookDispatchChecks::kCount, "the shared hook's checks ran the checks they name");
	RunSet(DimmerKeysChecks::Run, DimmerKeysChecks::kCount, "the dimmer keys' checks ran the checks they name");
	RunSet(ComposerChecks::Run, ComposerChecks::kCount, "the composer's checks ran the checks they name");
	RunSet(LifecycleChecks::Run, LifecycleChecks::kCount, "the moments' checks ran the checks they name");
	RunSet(ObjectRowsChecks::Run, ObjectRowsChecks::kCount, "the object-light library's checks ran the checks they name");
	RunSet(ApiRulesChecks::Run, ApiRulesChecks::kCount, "the plugin interface's rules' checks ran the checks they name");
	const int own = gChecks;
	RunSet(RowParkChecks::Run, RowParkChecks::kCount, "the parking rule's checks ran the checks they name");
	RunSet(NoteRingChecks::Run, NoteRingChecks::kCount, "the note ring's checks ran the checks they name");
	RunSet(EnbShaderLightsChecks::Run, EnbShaderLightsChecks::kCount, "the ENB shader lights' checks ran the checks they name");
	RunSet(FloorLightChecks::Run, FloorLightChecks::kCount, "the Floor Light Fix's checks ran the checks they name");
	RunSet(Po3TweaksChecks::Run, Po3TweaksChecks::kCount, "the Tweaks judge's checks ran the checks they name");
	RunSet(AdvancedSettingsChecks::Run, AdvancedSettingsChecks::kCount, "the advanced file's checks ran the checks they name");
	RunSet(SettingsFileChecks::Run, SettingsFileChecks::kCount, "the settings file reader's checks ran the checks they name");
	const int shared = RowParkChecks::kCount + NoteRingChecks::kCount + EnbShaderLightsChecks::kCount + FloorLightChecks::kCount +
	                   Po3TweaksChecks::kCount + AdvancedSettingsChecks::kCount + SettingsFileChecks::kCount;
	// the seven floor checks above are the test's own, counted with the shared sets' run here
	const int ran = gChecks - own;
	std::printf("testcore: %d checks, %d failed (%d of the kernel's own, %d from the shared check sets and their seven floors, which name %d)\n",
		gChecks, gFails, own, ran, shared);
	return gFails ? 1 : 0;
}
