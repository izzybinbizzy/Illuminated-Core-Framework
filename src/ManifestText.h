// Illuminated Core Framework: a data mod's files as text - what it names, and whether this core runs it
// Copyright (C) 2026 izzydoingit
// GPL-3.0-or-later; see the LICENSE file.
//
// Each data mod ships two small files. Its MMSF manifest (SKSE\Plugins\<id>settings.json, Mini's Micro-Systems Framework's
// format) says its id, its version and the range of the Core it runs with; MMSF reads it and warns the player at the main menu
// when the range is not met. The Core's module file (SKSE\Plugins\IlluminatedCore\Modules\<module>.json) says which part of
// the Core it wakes and which MMSF manifest is its own. Nothing of the Core is written inside the MMSF manifest: MMSF saves a
// manifest back from its own fields when a setting of it is changed, and drops every other field (its CompatibilityChecker.cpp,
// UpdateManifestBooleans). The Core reads both files to decide whether a part runs - MMSF only warns, it never stops a part.
// Nothing of the game in here, so the off-game tests read it as it is (tests\testcore.cpp). A file is hostile input: nothing
// here throws, and every text that reaches a message box is plain, short and one line.

#pragma once

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace ManifestText
{
	// format 2: the module file names its MMSF manifest, which holds the versions (format 1 was never released: 881)
	inline constexpr int              kFormat = 2;
	inline constexpr std::string_view kCore = "Illuminated Core Framework";
	// the Core's own id in MMSF's manifests: a mod's requirement on the Core names it
	inline constexpr std::string_view kCoreId = "IlluminatedCoreFramework";
	inline constexpr std::size_t      kMostNeeds = 32;
	inline constexpr std::size_t      kMostRequirements = 64;

	// up to three parts (1, 1.2, 1.2.3); a part left out is 0
	struct Version
	{
		std::array<std::uint32_t, 3> parts{};

		[[nodiscard]] constexpr auto operator<=>(const Version&) const = default;
	};

	[[nodiscard]] inline std::optional<Version> ParseVersion(std::string_view a_text) noexcept
	{
		Version     out;
		std::size_t part = 0;
		while (true) {
			const auto dot = a_text.find('.');
			const auto piece = a_text.substr(0, dot);
			if (part >= out.parts.size() || piece.empty() || piece.size() > 9) {
				return std::nullopt;
			}
			std::uint32_t value = 0;
			const auto*   end = piece.data() + piece.size();
			if (const auto [stop, ec] = std::from_chars(piece.data(), end, value); ec != std::errc{} || stop != end) {
				return std::nullopt;
			}
			out.parts[part++] = value;
			if (dot == std::string_view::npos) {
				return out;
			}
			a_text.remove_prefix(dot + 1);
		}
	}

	[[nodiscard]] inline std::string Shown(const Version& a_version)
	{
		return std::format("{}.{}.{}", a_version.parts[0], a_version.parts[1], a_version.parts[2]);
	}

	// printable ASCII on one line, not empty, at most a_most long, and no < or > (the game's message box reads those as markup):
	// the only text of a file a message box shows
	[[nodiscard]] inline bool Plain(std::string_view a_text, std::size_t a_most) noexcept
	{
		return !a_text.empty() && a_text.size() <= a_most &&
		       std::ranges::all_of(a_text, [](char a_c) { return a_c >= ' ' && a_c <= '~' && a_c != '<' && a_c != '>'; });
	}

	// ASCII letters in lower case: ids are matched in any case, as MMSF matches them and as Settings.ini reads its keys
	[[nodiscard]] inline std::string Lower(std::string_view a_text)
	{
		std::string out(a_text);
		std::ranges::transform(out, out.begin(), [](char a_c) { return a_c >= 'A' && a_c <= 'Z' ? static_cast<char>(a_c - 'A' + 'a') : a_c; });
		return out;
	}

	// the Core's module file
	struct Manifest
	{
		std::string              module;  // the part it wakes, in lower case
		std::string              title;
		std::string              mmsf;  // the id of the mod's own MMSF manifest, as written
		std::vector<std::string> needs{};
	};

	// the manifest, or what is wrong with the file in one plain sentence
	struct Read
	{
		std::optional<Manifest> manifest{};
		std::string             problem{};
	};

	// a mod's MMSF manifest, as far as the Core reads it
	struct Mmsf
	{
		std::string            id;           // as written
		Version                version{};    // the mod's version: the data version the Core judges
		Version                needsCore{};  // its requirement on the Core: the lowest version, 0 when it names none
		std::optional<Version> needsCoreMax{};
		std::string            notice{};  // the requirement's own plain line, when it has one
		// why the Core cannot judge by it, in one plain sentence; empty when it can. It is kept even so, whether MMSF loads it or
		// skips it whole for a field of the wrong kind: a module naming it is told why it stays off, and it still counts as a copy of
		// its id. Any other mod's is no concern of the Core's
		std::string problem{};
		// the file began with a byte order mark: MMSF's reader may refuse it (reflect-cpp over yyjson, read with no flag that
		// allows one - read in MMSF's source, not run), so MMSF may never warn about it
		bool marked{ false };
	};

	// an MMSF manifest, or why it is none; notOurs marks a *settings.json MMSF passes over (no "MMSFManifest": true, no id or no
	// version, or no { } at all): it is never the Core's to judge, so it is never named as a fault. problem: the reason, for a
	// line of the log at its lowest level
	struct MmsfRead
	{
		std::optional<Mmsf> mmsf{};
		std::string         problem{};
		bool                notOurs{ false };
	};

	namespace Detail
	{
		using json = nlohmann::json;

		[[nodiscard]] inline std::optional<std::string> Text(const json& a_object, const char* a_key)
		{
			const auto it = a_object.find(a_key);
			if (it == a_object.end() || !it->is_string()) {
				return std::nullopt;
			}
			return it->get<std::string>();
		}

		[[nodiscard]] inline std::optional<Version> VersionAt(const json& a_object, const char* a_key)
		{
			const auto text = Text(a_object, a_key);
			return text ? ParseVersion(*text) : std::nullopt;
		}

		[[nodiscard]] inline Read Problem(std::string a_what)
		{
			return { std::nullopt, std::move(a_what) };
		}

		// a *settings.json MMSF passes over: never the Core's to judge
		[[nodiscard]] inline MmsfRead NotMmsf(std::string a_why)
		{
			return { std::nullopt, std::move(a_why), true };
		}

		// a key written twice in one { }: MMSF's reader (reflect-cpp, parsing/ViewReader.hpp assign_if_field_matches) takes the
		// first and passes the rest over, where nlohmann keeps the last. This reader builds the tree as MMSF reads it, in one pass
		// that touches each value once: a later copy of a key is passed over whole as it is read. nlohmann's filter callback
		// cannot be used for it: at the end of every { } it walks the parent's whole list again for a discarded value, so a list
		// of many small { } costs the square of its length, which the file's size cap does not bound
		class FirstKeyReader final : public nlohmann::json_sax<json>
		{
		public:
			[[nodiscard]] json Take() && { return std::move(root); }

			bool null() override { return Put(json(nullptr)); }
			bool boolean(bool a_value) override { return Put(json(a_value)); }
			bool number_integer(number_integer_t a_value) override { return Put(json(a_value)); }
			bool number_unsigned(number_unsigned_t a_value) override { return Put(json(a_value)); }
			bool number_float(number_float_t a_value, const string_t&) override { return Put(json(a_value)); }
			bool string(string_t& a_value) override { return Put(json(std::move(a_value))); }
			// JSON text holds no binary value
			bool binary(binary_t&) override { return false; }
			bool start_object(std::size_t) override { return Open(json::value_t::object); }
			bool start_array(std::size_t) override { return Open(json::value_t::array); }
			bool end_object() override { return Close(); }
			bool end_array() override { return Close(); }

			bool key(string_t& a_key) override
			{
				// a key is read only inside a { }: one that is open, or one passed over
				if (skipped == 0) {
					skipNext = open.back()->contains(a_key);
					if (!skipNext) {
						pending = std::move(a_key);
					}
				}
				return true;
			}

			bool parse_error(std::size_t, const std::string&, const nlohmann::detail::exception&) override { return false; }

		private:
			// the value goes into the innermost open { } or [ ], or becomes the root. An open container's place stays valid: a [ ]
			// grows only after every container inside it has closed, and a { } keeps its members where they are
			json* Place(json a_value)
			{
				if (open.empty()) {
					root = std::move(a_value);
					return &root;
				}
				auto& parent = *open.back();
				if (parent.is_array()) {
					return &parent.emplace_back(std::move(a_value));
				}
				return &(parent[pending] = std::move(a_value));
			}

			// a value passed over is a later copy of a key, or anything inside one
			[[nodiscard]] bool PassedOver() noexcept
			{
				return skipped > 0 || std::exchange(skipNext, false);
			}

			bool Put(json a_value)
			{
				if (!PassedOver()) {
					Place(std::move(a_value));
				}
				return true;
			}

			bool Open(json::value_t a_kind)
			{
				if (PassedOver()) {
					++skipped;
				} else {
					open.push_back(Place(json(a_kind)));
				}
				return true;
			}

			bool Close()
			{
				if (skipped > 0) {
					--skipped;
				} else {
					open.pop_back();
				}
				return true;
			}

			json               root{};
			std::vector<json*> open{};
			string_t           pending{};
			std::size_t        skipped{ 0 };
			bool               skipNext{ false };
		};

		// nlohmann's lexer takes a NUL byte outside a string for the end of the text, so a file with one would be read only up to
		// it; JSON holds no NUL outside a string and refuses one inside, so a text holding one is no JSON (an escaped \u0000 is
		// six other bytes)
		[[nodiscard]] inline bool HasNul(std::string_view a_text) noexcept
		{
			return a_text.find('\0') != std::string_view::npos;
		}

		[[nodiscard]] inline json FirstKeyWins(std::string_view a_text)
		{
			FirstKeyReader reader;
			if (HasNul(a_text) || !json::sax_parse(a_text, &reader)) {
				return json(json::value_t::discarded);
			}
			return std::move(reader).Take();
		}

		// the first field MMSF's typed reader knows that holds another kind of value than it reads (rfl's JSON load of
		// Compatibility::Manifest and Requirement, include/CompatibilityManifest.h): MMSF then reads none of the file, every
		// requirement in it included. A field it does not know is passed over, as there; a null maximumVersion is its optional left
		// empty. Empty when every known field is right, the shape of "compatibility" aside
		[[nodiscard]] inline std::string WrongKind(const json& a_root)
		{
			const auto off = [](const json& a_object, const char* a_key, bool (json::*a_is)() const noexcept) {
				const auto it = a_object.find(a_key);
				return it != a_object.end() && !((*it).*a_is)();
			};
			for (const char* key : { "id", "version" }) {
				if (off(a_root, key, &json::is_string)) {
					return std::format("its \"{}\"", key);
				}
			}
			for (const char* key : { "MMSFManifest", "detailedLogging", "notifications" }) {
				if (off(a_root, key, &json::is_boolean)) {
					return std::format("its \"{}\"", key);
				}
			}
			// a "compatibility" that is no list, or an entry that is no { }, is refused after this with a line of its own
			const auto list = a_root.find("compatibility");
			if (list == a_root.end() || !list->is_array()) {
				return {};
			}
			for (const auto& need : *list) {
				if (!need.is_object()) {
					continue;
				}
				for (const char* key : { "id", "minimumVersion", "notification" }) {
					if (off(need, key, &json::is_string)) {
						return std::format("a \"compatibility\" entry's \"{}\"", key);
					}
				}
				if (off(need, "Required", &json::is_boolean)) {
					return "a \"compatibility\" entry's \"Required\"";
				}
				if (const auto max = need.find("maximumVersion"); max != need.end() && !max->is_string() && !max->is_null()) {
					return "a \"compatibility\" entry's \"maximumVersion\"";
				}
			}
			return {};
		}

		inline constexpr std::string_view kMark = "\xEF\xBB\xBF";

		[[nodiscard]] inline std::string_view NoMark(std::string_view a_text) noexcept
		{
			if (a_text.starts_with(kMark)) {
				a_text.remove_prefix(kMark.size());
			}
			return a_text;
		}
	}

	// whether MMSF takes a file of this name for a manifest (CompatibilityChecker.cpp LoadManifests, main a0912a8): its extension
	// exactly ".json" (a path compare there, so the case counts) and the name ending in "settings.json" in any case. Read on the
	// name as Windows holds it, so no other mod's file name is turned to text before it is known to be one
	[[nodiscard]] constexpr bool MmsfName(std::wstring_view a_name) noexcept
	{
		constexpr std::wstring_view kEnding = L"settings.json";
		if (a_name.size() < kEnding.size() || !a_name.ends_with(L".json")) {
			return false;
		}
		for (std::size_t i = 0; i < kEnding.size(); ++i) {
			auto c = a_name[a_name.size() - kEnding.size() + i];
			if (c >= L'A' && c <= L'Z') {
				c = static_cast<wchar_t>(c - L'A' + L'a');
			}
			if (c != kEnding[i]) {
				return false;
			}
		}
		return true;
	}

	[[nodiscard]] inline Read Parse(std::string_view a_text)
	{
		using Detail::Problem;
		const auto root = Detail::HasNul(a_text) ? Detail::json(Detail::json::value_t::discarded) :
		                                           Detail::json::parse(Detail::NoMark(a_text), nullptr, false);
		if (root.is_discarded() || !root.is_object()) {
			return Problem("the file is not one { } of settings");
		}
		const auto format = root.find("format");
		// 2 and 2.0 are the same format, as ObjectRows reads format=1.0
		if (format == root.end() || !format->is_number() || format->get<double>() != static_cast<double>(kFormat)) {
			return Problem(std::format("its \"format\" is not {}", kFormat));
		}
		Manifest   out;
		const auto module = Detail::Text(root, "module");
		if (!module || !Plain(*module, 32)) {
			return Problem("it names no \"module\"");
		}
		// a part's id in any case, as Settings.ini reads its key: "Wards" is the wards part, never an unknown module. A mod with no
		// title is shown under the id as its author wrote it
		out.module = Lower(*module);
		auto title = Detail::Text(root, "title");
		out.title = title && Plain(*title, 80) ? std::move(*title) : *module;
		auto mmsf = Detail::Text(root, "mmsf");
		if (!mmsf || !Plain(*mmsf, 64)) {
			return Problem("it names no \"mmsf\" manifest of its own");
		}
		out.mmsf = std::move(*mmsf);
		if (const auto needs = root.find("needs"); needs != root.end()) {
			if (!needs->is_array() || needs->size() > kMostNeeds) {
				return Problem("its \"needs\" is not a short list of names");
			}
			for (const auto& need : *needs) {
				if (!need.is_string() || !Plain(need.get_ref<const std::string&>(), 32)) {
					return Problem("its \"needs\" is not a short list of names");
				}
				out.needs.push_back(need.get<std::string>());
			}
		}
		return { std::move(out), {} };
	}

	// an MMSF manifest (Minizbot2012/MMSF, include/CompatibilityManifest.h): only an object with "MMSFManifest": true, a
	// non-empty "id" and a non-empty "version" is one, as MMSF loads it (LoadManifests passes over one with an empty id or
	// version); a field MMSF does not know is passed over, and of a key written twice the first counts. The Core reads the id, the
	// version and the requirement naming the Core (any case); every other requirement is MMSF's to judge, but a known field of the
	// wrong kind in any of them makes MMSF read none of the file (WrongKind). MMSF reads a version of any number of parts; the
	// Core reads three at most (ParseVersion), which every manifest of ours keeps to. A manifest the Core cannot judge by keeps
	// its id with the reason in problem: it matters only to a module naming that id
	[[nodiscard]] inline MmsfRead ParseMmsf(std::string_view a_text)
	{
		const bool marked = a_text.starts_with(Detail::kMark);
		const auto root = Detail::FirstKeyWins(Detail::NoMark(a_text));
		if (root.is_discarded() || !root.is_object()) {
			return Detail::NotMmsf("the file is not one { } of settings");
		}
		const auto flag = root.find("MMSFManifest");
		if (flag == root.end() || !flag->is_boolean() || !flag->get<bool>()) {
			return Detail::NotMmsf("it is no MMSF manifest");
		}
		auto       id = Detail::Text(root, "id");
		const auto version = Detail::Text(root, "version");
		if (!id || id->empty() || !version || version->empty()) {
			return Detail::NotMmsf("it names no \"id\" or no \"version\", so MMSF passes it over too");
		}
		Mmsf out;
		out.id = std::move(*id);
		out.marked = marked;
		const auto refused = [&](std::string a_why) {
			out.problem = a_why;
			return MmsfRead{ std::move(out), std::move(a_why), false };
		};
		// MMSF reads none of such a file, so the Core never counts it as read by MMSF (CoreSeen, MmsfSays): its box names it
		if (const auto wrong = Detail::WrongKind(root); !wrong.empty()) {
			return refused(std::format("{} holds a value of another kind than MMSF reads, so MMSF reads none of the file", wrong));
		}
		const auto read = ParseVersion(*version);
		if (!read) {
			return refused("its \"version\" is not a version such as 1.0.0 (three numbers at most)");
		}
		out.version = *read;
		if (const auto list = root.find("compatibility"); list != root.end()) {
			if (!list->is_array() || list->size() > kMostRequirements) {
				return refused("its \"compatibility\" is not a short list");
			}
			bool seen = false;
			for (const auto& need : *list) {
				if (!need.is_object()) {
					return refused("its \"compatibility\" holds an entry that is not one { }");
				}
				const auto needId = Detail::Text(need, "id");
				if (!needId || Lower(*needId) != Lower(kCoreId)) {
					continue;
				}
				if (seen) {
					return refused(std::format("it names {} twice in its \"compatibility\"", kCoreId));
				}
				seen = true;
				const auto lowest = Detail::VersionAt(need, "minimumVersion");
				if (!lowest) {
					return refused(std::format("its \"minimumVersion\" for {} is not a version such as 1.0.0", kCoreId));
				}
				out.needsCore = *lowest;
				// null is MMSF's own way to write no maximum (its optional left empty)
				if (const auto max = need.find("maximumVersion"); max != need.end() && !max->is_null()) {
					out.needsCoreMax = Detail::VersionAt(need, "maximumVersion");
					if (!out.needsCoreMax) {
						return refused(std::format("its \"maximumVersion\" for {} is not a version such as 1.0.0", kCoreId));
					}
					// a range no core meets: MMSF calls it invalid (CompatibilityChecker.cpp EvaluateCompatibility, main a0912a8), so the
					// core says what is wrong with the file instead of naming a version to update to that would not help
					if (out.needsCore > *out.needsCoreMax) {
						return refused(std::format("its \"minimumVersion\" for {} is above its \"maximumVersion\"", kCoreId));
					}
				}
				if (auto notice = Detail::Text(need, "notification"); notice && Plain(*notice, 200)) {
					out.notice = std::move(*notice);
				}
			}
		}
		return { std::move(out), {}, false };
	}

	// what this core knows of a module: its id and the lowest data version it runs
	struct Known
	{
		std::string_view id;
		Version          lowestData{};
		// a lighting mod: two of them installed light the same spells twice, so neither runs
		bool lighting{ false };
	};

	enum class Verdict : std::uint8_t
	{
		kRuns,
		kUnknownModule,
		kNoMmsf,
		kMmsfTwice,
		kMmsfUnusable,
		kDataTooOld,
		kCoreTooOld,
		kCoreTooNew,
		kNeedsMissing
	};

	// MMSF itself warns the player at the main menu about these (EvaluateCompatibility, main a0912a8: an id declared twice, a
	// requirement's range not met): the Core lists them on Problems found and in its log, and adds no line of its own to a box
	// when MMSF read the same files (MmsfSays, the plan's M2)
	[[nodiscard]] constexpr bool MmsfWarns(Verdict a_verdict) noexcept
	{
		return a_verdict == Verdict::kMmsfTwice || a_verdict == Verdict::kCoreTooOld || a_verdict == Verdict::kCoreTooNew;
	}

	[[nodiscard]] inline const Known* Find(std::span<const Known> a_known, std::string_view a_module) noexcept
	{
		const auto it = std::ranges::find(a_known, a_module, &Known::id);
		return it == a_known.end() ? nullptr : &*it;
	}

	// the MMSF manifests holding this id (any case, as MMSF keys them): the first, and how many
	struct Found
	{
		const Mmsf* first{ nullptr };
		std::size_t count{ 0 };
	};

	[[nodiscard]] inline Found FindMmsf(std::span<const Mmsf> a_all, std::string_view a_id)
	{
		Found      out;
		const auto id = Lower(a_id);
		for (const auto& one : a_all) {
			if (Lower(one.id) == id) {
				if (!out.first) {
					out.first = &one;
				}
				++out.count;
			}
		}
		return out;
	}

	// the module's own MMSF manifest when exactly one holds its id and the Core can judge by it, else nullptr
	[[nodiscard]] inline const Mmsf* OwnMmsf(const Manifest& a_manifest, std::span<const Mmsf> a_all)
	{
		const auto found = FindMmsf(a_all, a_manifest.mmsf);
		return found.count == 1 && found.first->problem.empty() ? found.first : nullptr;
	}

	// the Core's own MMSF manifest as MMSF reads it: there once, read whole with no byte order mark, at this Core's version - only
	// then does MMSF measure each mod's range against the Core that runs
	[[nodiscard]] inline bool CoreSeen(std::span<const Mmsf> a_all, const Version& a_core)
	{
		const auto found = FindMmsf(a_all, kCoreId);
		return found.count == 1 && !found.first->marked && found.first->problem.empty() && found.first->version == a_core;
	}

	// whether MMSF's own box already says a verdict's line (MMSF loaded): a verdict MMSF warns about (MmsfWarns), every copy of
	// the mod's manifest one MMSF reads as the Core read it, and for a range the Core's own manifest seen (CoreSeen). Anything in
	// doubt goes in the Core's box too: the same thing said twice costs less than a part off with no box at all
	[[nodiscard]] inline bool MmsfSays(const Manifest& a_manifest, std::span<const Mmsf> a_all, Verdict a_verdict, const Version& a_core)
	{
		if (!MmsfWarns(a_verdict)) {
			return false;
		}
		const auto id = Lower(a_manifest.mmsf);
		for (const auto& one : a_all) {
			if (Lower(one.id) == id && (one.marked || !one.problem.empty())) {
				return false;
			}
		}
		return a_verdict == Verdict::kMmsfTwice || CoreSeen(a_all, a_core);
	}

	// the first need this core does not have, or nothing
	[[nodiscard]] inline std::optional<std::string_view> Missing(const Manifest& a_manifest, std::span<const std::string_view> a_features) noexcept
	{
		for (const auto& need : a_manifest.needs) {
			if (std::ranges::find(a_features, std::string_view(need)) == a_features.end()) {
				return std::string_view(need);
			}
		}
		return std::nullopt;
	}

	// a_mmsf: every MMSF manifest read this start (ParseMmsf)
	[[nodiscard]] inline Verdict Judge(const Manifest& a_manifest, std::span<const Mmsf> a_mmsf, std::span<const Known> a_known, const Version& a_core,
		std::span<const std::string_view> a_features)
	{
		const auto* known = Find(a_known, a_manifest.module);
		if (!known) {
			return Verdict::kUnknownModule;
		}
		const auto found = FindMmsf(a_mmsf, a_manifest.mmsf);
		if (found.count == 0) {
			return Verdict::kNoMmsf;
		}
		if (found.count > 1) {
			return Verdict::kMmsfTwice;
		}
		const auto& own = *found.first;
		if (!own.problem.empty()) {
			return Verdict::kMmsfUnusable;
		}
		if (own.version < known->lowestData) {
			return Verdict::kDataTooOld;
		}
		if (own.needsCore > a_core) {
			return Verdict::kCoreTooOld;
		}
		if (own.needsCoreMax && a_core > *own.needsCoreMax) {
			return Verdict::kCoreTooNew;
		}
		return Missing(a_manifest, a_features) ? Verdict::kNeedsMissing : Verdict::kRuns;
	}

	// the line the box, the menu and the log show for a module that stays off; empty for one that runs
	[[nodiscard]] inline std::string Line(const Manifest& a_manifest, std::span<const Mmsf> a_all, Verdict a_verdict, std::span<const Known> a_known,
		const Version& a_core, std::span<const std::string_view> a_features)
	{
		const auto* own = OwnMmsf(a_manifest, a_all);
		const auto  name = own ? std::format("{} {}", a_manifest.title, Shown(own->version)) : a_manifest.title;
		switch (a_verdict) {
		case Verdict::kUnknownModule:
			return std::format("{} names a part (\"{}\") this {} does not have. It stays off.", name, a_manifest.module, kCore);
		case Verdict::kNoMmsf:
			return std::format(
				"{} is missing its MMSF settings file (the one with the id \"{}\"), or that file could not be read. It stays off "
				"until the mod is installed again.",
				name, a_manifest.mmsf);
		case Verdict::kMmsfTwice:
			return std::format("Two MMSF settings files name \"{}\": an old and a new copy of {}. It stays off until one is removed.",
				a_manifest.mmsf, name);
		case Verdict::kMmsfUnusable:
			{
				// a file the mod's author wrote wrong (a version of four numbers, a range no core meets) is mended by an update, a
				// damaged copy by installing again: both named
				const auto found = FindMmsf(a_all, a_manifest.mmsf);
				return std::format(
					"{}'s MMSF settings file (the one with the id \"{}\") cannot be used: {}. It stays off until the mod is "
					"updated or installed again.",
					name, a_manifest.mmsf, found.first ? found.first->problem : std::string("it could not be read"));
			}
		case Verdict::kDataTooOld:
			{
				const auto* known = Find(a_known, a_manifest.module);
				return std::format("{} is older than this {} runs ({} or newer). It stays off until it is updated.", name, kCore,
					Shown(known ? known->lowestData : Version{}));
			}
		case Verdict::kCoreTooOld:
			if (own && !own->notice.empty()) {
				return own->notice;
			}
			return std::format("{} needs {} {} or newer; this is {}. It stays off until {} is updated.", name, kCore,
				Shown(own ? own->needsCore : Version{}), Shown(a_core), kCore);
		case Verdict::kCoreTooNew:
			return std::format("{} was made for {} up to {}; this is {}. It stays off until it is updated.", name, kCore,
				Shown(own ? own->needsCoreMax.value_or(Version{}) : Version{}), Shown(a_core));
		case Verdict::kNeedsMissing:
			return std::format("{} needs \"{}\", which this {} does not have. It stays off.", name, Missing(a_manifest, a_features).value_or("?"), kCore);
		case Verdict::kRuns:
		default:
			return {};
		}
	}

	// the module ids named by more than one module file: an old and a new copy of one mod both installed keep that module off
	[[nodiscard]] inline std::vector<std::string> Duplicates(std::span<const Manifest> a_manifests)
	{
		std::vector<std::string> out;
		for (std::size_t i = 0; i < a_manifests.size(); ++i) {
			const auto& id = a_manifests[i].module;
			const auto  same = std::ranges::count(a_manifests, id, &Manifest::module);
			if (same > 1 && std::ranges::find(out, id) == out.end()) {
				out.push_back(id);
			}
		}
		return out;
	}
}
