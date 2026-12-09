// Illuminated Core Framework: the survey - which parts run this session, which stay off, and every line a player is told
// Copyright (C) 2026 izzydoingit
// GPL-3.0-or-later; see the LICENSE file.
//
// One look at post-load, from text alone: the module files found, the MMSF manifests they name, the switches file, the old plugin
// files still loaded. Its result is what the log, the menu's Installed and Problems found pages, the one message box and DevBench
// all show, so the four never disagree; the box leaves out only what MMSF's own box at the main menu already says. Nothing of the game in here (tests\testcore.cpp); every file is hostile input and nothing throws.

#pragma once

#include "ManifestText.h"
#include "SwitchesText.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace SurveyText
{
	using ManifestText::Known;
	using ManifestText::Manifest;
	using ManifestText::Mmsf;
	using ManifestText::Verdict;
	using ManifestText::Version;

	// a file of the Modules folder: its name, and its text when it could be read
	struct File
	{
		std::string                name{};
		std::optional<std::string> text{};
	};

	// a version of a mod from before the core, found installed: the part it belongs to, the mod's name, the file that shows it,
	// and whether that file is a plugin that runs
	struct Old
	{
		std::string_view part{};
		std::string_view name{};
		std::string_view file{};
		bool             runs{ false };
	};

	struct Input
	{
		std::span<const File>             files{};
		std::string_view                  switches{};
		std::span<const Known>            parts{};
		Version                           core{};
		std::span<const std::string_view> features{};
		std::span<const Old>              old{};
		// Settings.ini is there but could not be read: every switch counts as on, and the file is not written over
		bool switchesUnread{ false };
		// files of the Modules folder left unread because it holds more than a start reads
		std::size_t leftOut{ 0 };
		// the Modules folder is there but its listing stopped on an error: a mod's file may not have been reached
		bool folderUnread{ false };
		// every MMSF manifest of SKSE\Plugins (ManifestText::ParseMmsf), and whether that folder's listing stopped on an error
		std::span<const Mmsf> mmsf{};
		bool                  mmsfUnread{ false };
		// MMSF's own plugin is loaded: only then does its box at the main menu say what ManifestText::MmsfSays leaves out of the
		// core's. A player who left the requirement out gets those lines in the core's box; the requirement itself is named on the
		// page and in the log only, never in a box (his rule of 2026-12-02, plugin coding.md section 3)
		bool mmsfRuns{ true };
		// MMSF manifests of SKSE\Plugins left unread because it holds more than a start reads
		std::size_t mmsfLeftOut{ 0 };
	};

	enum class State : std::uint8_t
	{
		kRuns,
		kSwitchedOff,
		kStaysOff
	};

	// one installed mod, as the Installed page shows it
	struct Row
	{
		std::string module{};
		std::string title{};
		// the mod's version from its MMSF manifest; none when that manifest is missing, held twice or cannot be used
		std::optional<Version> dataVersion{};
		State                  state{ State::kStaysOff };
		// whether this core has the part at all, and whether two files name it: a row carries a switch only when known and not twice
		bool known{ false };
		bool twice{ false };
	};

	struct Survey
	{
		std::vector<Row> rows{};
		// every line the Problems found page, the log and DevBench show, the most serious first
		std::vector<std::string> problems{};
		// the lines of problems the box shows, in the same order: all but what MMSF's own box already says (ManifestText::MmsfSays,
		// while MMSF runs)
		std::vector<std::string> boxLines{};
		// every part this core has with its switch as the file gives it, in the parts' order: what a save writes back
		std::vector<std::pair<std::string_view, bool>> switches{};
		// Settings.ini could not be read: a switch moved this session is kept for the session and not written
		bool switchesUnread{ false };
		// the Modules folder held a file, or could not be listed: with no row then, files were there and none could be used
		bool filesFound{ false };
	};

	// a row's name as the menu and the log show it: its title, and the mod's version when its MMSF manifest gave one
	[[nodiscard]] inline std::string Named(const Row& a_row)
	{
		return a_row.dataVersion ? std::format("{} {}", a_row.title, ManifestText::Shown(*a_row.dataVersion)) : a_row.title;
	}

	namespace Detail
	{
		// a file's name as a line may show it: a name that is not plain text is not repeated
		[[nodiscard]] inline std::string Shown(std::string_view a_name)
		{
			return ManifestText::Plain(a_name, 80) ? std::format("\"{}\"", a_name) : std::string("A file in the Modules folder");
		}
	}

	[[nodiscard]] inline Survey Look(const Input& a_in)
	{
		Survey                   out;
		std::vector<Manifest>    found;
		std::vector<std::string> broken;
		// a line for the page and the log, and for the box unless MMSF's box says it already
		const auto say = [&](std::string a_line, bool a_box = true) {
			if (a_box) {
				out.boxLines.push_back(a_line);
			}
			out.problems.push_back(std::move(a_line));
		};
		for (const auto& file : a_in.files) {
			if (!file.text) {
				broken.push_back(std::format("{} could not be read. It is left out.", Detail::Shown(file.name)));
				continue;
			}
			auto read = ManifestText::Parse(*file.text);
			if (!read.manifest) {
				broken.push_back(std::format("{} is left out: {}.", Detail::Shown(file.name), read.problem));
				continue;
			}
			found.push_back(std::move(*read.manifest));
		}
		// a fixed order whatever order the folder gave: the parts' own order, then by name
		const auto place = [&](const Manifest& a_manifest) {
			const auto* known = ManifestText::Find(a_in.parts, a_manifest.module);
			return known ? static_cast<std::size_t>(known - a_in.parts.data()) : a_in.parts.size();
		};
		std::ranges::stable_sort(found, [&](const Manifest& a_left, const Manifest& a_right) {
			return std::pair(place(a_left), std::string_view(a_left.title)) < std::pair(place(a_right), std::string_view(a_right.title));
		});

		std::vector<std::string_view> ids;
		for (const auto& part : a_in.parts) {
			ids.push_back(part.id);
		}
		const auto file = SwitchesText::Parse(a_in.switches, ids);
		for (const auto& part : a_in.parts) {
			out.switches.emplace_back(part.id, SwitchesText::IsOn(file, part.id));
		}

		// two lighting mods installed light every spell twice, in the plugin and in the files their light frameworks read
		std::vector<const Manifest*> lighting;
		for (const auto& manifest : found) {
			const auto* known = ManifestText::Find(a_in.parts, manifest.module);
			if (known && known->lighting && std::ranges::none_of(lighting, [&](const Manifest* a_m) { return a_m->module == manifest.module; })) {
				lighting.push_back(&manifest);
			}
		}
		const bool clash = lighting.size() > 1;

		// a requirement left out: the core's parts still run (the core reads the MMSF manifests itself), but MMSF's own box is
		// missing, so the lines it would have said go in the core's (below). The requirement itself is said on the page and in the
		// log only: a missing or old required file is never a box (his rule of 2026-12-02, plugin coding.md section 3)
		// a mod is installed when its module file is there, read or not: a mod whose file is broken still needs MMSF once it is
		// put right, so the requirement is named beside the broken file's own line
		const bool modInstalled = !a_in.files.empty();
		if (!a_in.mmsfRuns && modInstalled) {
			say(std::format("Mini's Micro-Systems Framework (MMSF) is not loaded. {} needs it: install it, then start the game again.",
					ManifestText::kCore),
				false);
		}
		// MMSF measures every mod's range against the core's own manifest: missing, it warns that the core is not installed; held
		// twice or from another version, it measures against the wrong core. Said once on the page and in the log (the core's own
		// required file, so never in the box), and the range lines then go in the box. Not found in a folder read only in part is
		// not called missing: the line naming the unread folder says it
		const auto coreCopies = ManifestText::FindMmsf(a_in.mmsf, ManifestText::kCoreId).count;
		const bool partRead = a_in.mmsfUnread || a_in.mmsfLeftOut > 0;
		if (a_in.mmsfRuns && modInstalled && !ManifestText::CoreSeen(a_in.mmsf, a_in.core) && (coreCopies > 0 || !partRead)) {
			say(coreCopies == 0 ?
					std::format("{}'s own MMSF settings file ({}settings.json) is missing, so MMSF cannot check the mods that need it. "
								"Install {} again.",
						ManifestText::kCore, ManifestText::kCoreId, ManifestText::kCore) :
					std::format("{}'s own MMSF settings file does not match this {} ({}) or cannot be read by MMSF, so MMSF cannot check "
								"the mods that need it against this version. Install {} again, and remove any other copy of {}settings.json.",
						ManifestText::kCore, ManifestText::kCore, ManifestText::Shown(a_in.core), ManifestText::kCore, ManifestText::kCoreId),
				false);
		}
		const auto twice = ManifestText::Duplicates(found);
		for (const auto& id : twice) {
			say(std::format(
				"Two files in the Modules folder name the part \"{}\": an old and a new copy of one mod. It stays off until one is removed.", id));
		}
		if (clash) {
			say(std::format("{} and {} are both installed. Both light the same spells, so neither runs. One of the two has to be removed.",
				lighting[0]->title, lighting[1]->title));
		}
		// an old version's plugin that still runs always counts; its files alone only while no new data of that mod is installed
		// (an update over the old files leaves some behind, and the new data's manifest says which version is in use)
		const auto counts = [&](const Old& a_old) {
			return a_old.runs || std::ranges::find(found, a_old.part, &Manifest::module) == found.end();
		};
		for (const auto& old : a_in.old) {
			if (!counts(old)) {
				continue;
			}
			say(old.runs ? std::format("A version of {} from before {} is still installed and keeps running (\"{}\"). Its part of {} stays "
									   "off until that version is removed.",
							   old.name, ManifestText::kCore, old.file, ManifestText::kCore) :
						   std::format("Files of {} from a version before {} are installed (\"{}\"). That version does not run with {}: "
									   "it has to be updated or removed.",
							   old.name, ManifestText::kCore, old.file, ManifestText::kCore));
		}
		for (const auto& manifest : found) {
			const auto* known = ManifestText::Find(a_in.parts, manifest.module);
			const auto* own = ManifestText::OwnMmsf(manifest, a_in.mmsf);
			Row         row{ manifest.module, manifest.title, own ? std::optional(own->version) : std::nullopt, State::kRuns, known != nullptr, false };
			const auto  verdict = ManifestText::Judge(manifest, a_in.mmsf, a_in.parts, a_in.core, a_in.features);
			if (std::ranges::find(twice, manifest.module) != twice.end()) {
				row.state = State::kStaysOff;
				row.twice = true;
			} else if (verdict != Verdict::kRuns) {
				row.state = State::kStaysOff;
				say(ManifestText::Line(manifest, a_in.mmsf, verdict, a_in.parts, a_in.core, a_in.features),
					!a_in.mmsfRuns || !ManifestText::MmsfSays(manifest, a_in.mmsf, verdict, a_in.core));
			} else if (std::ranges::any_of(a_in.old, [&](const Old& a_old) { return a_old.runs && a_old.part == manifest.module; }) ||
					   (clash && known && known->lighting)) {
				row.state = State::kStaysOff;
			} else if (!SwitchesText::IsOn(file, manifest.module)) {
				row.state = State::kSwitchedOff;
			}
			out.rows.push_back(std::move(row));
		}
		for (auto& line : broken) {
			say(std::move(line));
		}
		out.filesFound = !a_in.files.empty() || a_in.folderUnread || a_in.leftOut > 0;
		if (a_in.folderUnread) {
			say(
				"The Modules folder (SKSE\\Plugins\\IlluminatedCore\\Modules) could not be read to its end, so an installed mod may "
				"be missing here. Check that the folder can be opened, then start the game again.");
		}
		if (a_in.leftOut > 0) {
			say(std::format("The Modules folder holds more files than are read at a start: {} left unread.", a_in.leftOut));
		}
		if (a_in.mmsfUnread) {
			say("The SKSE\\Plugins folder could not be read to its end, so a mod's MMSF settings file may be missing here. Check that the "
				"folder can be opened, then start the game again.");
		}
		if (a_in.mmsfLeftOut > 0) {
			say(std::format(
				"The SKSE\\Plugins folder holds more MMSF settings files than are read at a start: {} left unread, so a mod's "
				"own may be missing here.",
				a_in.mmsfLeftOut));
		}
		if (a_in.switchesUnread) {
			out.switchesUnread = true;
			say("Settings.ini could not be read, so every switch counts as on. The file is left as it is until it can be read.");
		}
		for (const auto& problem : file.problems) {
			say(std::format("Settings.ini, {}.", problem));
		}
		// a switch kept for a part this core does not have: on the page and in the log, never in the box (every save writes it back)
		for (const auto& note : file.notes) {
			say(std::format("Settings.ini, {}.", note), false);
		}
		return out;
	}

	// the survey kept when the look itself failed: no part runs, and one line says so wherever a survey is shown
	[[nodiscard]] inline Survey Failed()
	{
		Survey out;
		out.filesFound = true;
		out.problems.emplace_back(
			"What is installed could not be worked out when the game started, so no mod's part runs. IlluminatedCore.log names the "
			"error. Start the game again.");
		out.boxLines = out.problems;
		return out;
	}

	// the ids of the parts that run this session, in the parts' order
	[[nodiscard]] inline std::vector<std::string_view> Awake(const Survey& a_survey, std::span<const Known> a_parts)
	{
		std::vector<std::string_view> out;
		for (const auto& part : a_parts) {
			if (std::ranges::any_of(a_survey.rows, [&](const Row& a_row) { return a_row.state == State::kRuns && a_row.module == part.id; })) {
				out.push_back(part.id);
			}
		}
		return out;
	}

	// the lines of a box may hold this many characters together: the game's message box has no scroll bar
	inline constexpr std::size_t kBoxRoom = 600;

	// SKSE Menu Framework, a requirement of the core (his checklist 1175) on the games it is made for: it has no Skyrim VR version
	enum class Menu
	{
		kLoaded,
		kMissing,
		kNoneOnVr
	};

	[[nodiscard]] constexpr std::string_view MenuWord(Menu a_menu) noexcept
	{
		switch (a_menu) {
		case Menu::kLoaded:
			return "loaded";
		case Menu::kMissing:
			return "missing";
		default:
			return "none on VR";
		}
	}

	// the log's line when it did not load: a missing requirement is never a box (his rule of 2026-12-02, plugin coding.md section 3),
	// and with no menu there is no Problems found page to hold it
	inline constexpr std::string_view kNoMenu =
		"SKSE Menu Framework is required and did not load. Install it from Nexus (mod 120352): until then there are no settings "
		"pages, and Settings.ini still applies.";

	// the one box of a start: the first box lines in full while they fit (the first always, a_most at most), the rest counted.
	// Empty when there is nothing MMSF's own box does not already say. A missing requirement is never in it - SKSE Menu Framework
	// (kNoMenu, the log's), MMSF, the core's own MMSF file (Look keeps those to the page and the log); a_menu says only where the
	// whole list can be read
	[[nodiscard]] inline std::string BoxText(const Survey& a_survey, Menu a_menu, std::size_t a_most = 5)
	{
		const auto& lines = a_survey.boxLines;
		if (lines.empty()) {
			return {};
		}
		std::string out = std::format("{}\n", ManifestText::kCore);
		std::size_t shown = 0;
		std::size_t used = 0;
		while (shown < std::min(a_most, lines.size()) && (shown == 0 || used + lines[shown].size() <= kBoxRoom)) {
			used += lines[shown].size();
			out += std::format("\n- {}", lines[shown++]);
		}
		if (const auto rest = lines.size() - shown; rest > 0) {
			out += std::format("\n\nAnd {} more.", rest);
		}
		// without the menu framework there is no Problems found page to point at
		out += a_menu == Menu::kLoaded ? "\n\nThe whole list is on the Problems found page of the menu and in IlluminatedCore.log." :
		                                 "\n\nThe whole list is in IlluminatedCore.log.";
		return out;
	}
}
