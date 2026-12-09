// Illuminated Core Framework: its own small settings file as text - one switch per mod's part
// Copyright (C) 2026 izzydoingit
// GPL-3.0-or-later; see the LICENSE file.
//
// SKSE\Plugins\IlluminatedCore\Settings.ini, section [Modules], one line per part: `illuminated = on`; section [Mods], one line per
// mod that uses the plugin interface or the script functions: `Some Mod = off`. The menu's Installed
// page writes it; a player whose menu does not open edits it by hand. A switch takes hold from the next game start. Read the way
// people edit a file: a byte order mark, any case, spaces, notes after ; or #. Nothing of the game in here (tests\testcore.cpp).

#pragma once

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <format>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace SwitchesText
{
	[[nodiscard]] inline std::string_view Trim(std::string_view a_text) noexcept
	{
		const auto space = [](char a_c) { return std::isspace(static_cast<unsigned char>(a_c)) != 0; };
		while (!a_text.empty() && space(a_text.front())) {
			a_text.remove_prefix(1);
		}
		while (!a_text.empty() && space(a_text.back())) {
			a_text.remove_suffix(1);
		}
		return a_text;
	}

	[[nodiscard]] inline bool Same(std::string_view a_left, std::string_view a_right) noexcept
	{
		return std::ranges::equal(a_left, a_right, [](char a_x, char a_y) {
			return std::tolower(static_cast<unsigned char>(a_x)) == std::tolower(static_cast<unsigned char>(a_y));
		});
	}

	// on / off, true / false, yes / no, 1 / 0, in any case; anything else is no answer
	[[nodiscard]] inline std::optional<bool> OnOff(std::string_view a_text) noexcept
	{
		for (const auto word : { "on", "true", "yes", "1" }) {
			if (Same(a_text, word)) {
				return true;
			}
		}
		for (const auto word : { "off", "false", "no", "0" }) {
			if (Same(a_text, word)) {
				return false;
			}
		}
		return std::nullopt;
	}

	// text saved as UTF-16 (Notepad's "Unicode"), which reads as no line at all: told apart from UTF-8 by its mark or a zero
	// byte, which no UTF-8 settings file holds. Such a file is one that could not be read: said so, never written over
	[[nodiscard]] inline bool Wide(std::string_view a_text) noexcept
	{
		return a_text.starts_with("\xFF\xFE") || a_text.starts_with("\xFE\xFF") || a_text.find('\0') != std::string_view::npos;
	}

	struct Read
	{
		// one answer per part the file names, in the file's order, each part once
		std::vector<std::pair<std::string_view, bool>> switches{};
		// each line that could not be used, with its line number
		std::vector<std::string> problems{};
		// a well-formed line naming a part this core does not have (a newer or older version's part, one typed ahead of its mod):
		// kept as written, so a save writes it back and a later core that has the part finds the player's switch
		std::vector<std::pair<std::string, bool>> others{};
		// each kept line, with its line number: for the page and the log, never a box - a line every save writes back would
		// otherwise name itself at every start with nothing in the menu to clear it
		std::vector<std::string> notes{};
	};

	// a_modules: the ids this core knows; the views in the result point into it
	[[nodiscard]] inline Read Parse(std::string_view a_text, std::span<const std::string_view> a_modules)
	{
		Read        out;
		bool        ours = false;
		std::size_t number = 0;
		if (a_text.starts_with("\xEF\xBB\xBF")) {
			a_text.remove_prefix(3);
		}
		while (!a_text.empty()) {
			const auto end = a_text.find('\n');
			auto       line = a_text.substr(0, end);
			a_text.remove_prefix(end == std::string_view::npos ? a_text.size() : end + 1);
			++number;
			line = Trim(line.substr(0, line.find_first_of(";#")));
			if (line.empty()) {
				continue;
			}
			if (line.front() == '[' && line.back() == ']') {
				ours = Same(Trim(line.substr(1, line.size() - 2)), "Modules");
				continue;
			}
			if (!ours) {
				continue;
			}
			const auto eq = line.find('=');
			const auto key = Trim(line.substr(0, eq));
			const auto known = std::ranges::find_if(a_modules, [key](std::string_view a_id) { return Same(a_id, key); });
			if (eq == std::string_view::npos) {
				out.problems.push_back(std::format("line {}: no = on this line", number));
				continue;
			}
			if (known == a_modules.end()) {
				const auto other = OnOff(Trim(line.substr(eq + 1)));
				if (!key.empty() && other &&
					std::ranges::none_of(out.others, [key](const auto& a_line) { return Same(a_line.first, key); })) {
					out.others.emplace_back(std::string(key), *other);
					out.notes.push_back(std::format("line {}: no part of this name in this version; its switch is kept for a version that has it", number));
				} else {
					out.problems.push_back(std::format("line {}: no part of this name", number));
				}
				continue;
			}
			const auto answer = OnOff(Trim(line.substr(eq + 1)));
			if (!answer) {
				out.problems.push_back(std::format("line {}: {} is neither on nor off; it stays on", number, *known));
				continue;
			}
			if (std::ranges::find(out.switches, *known, &std::pair<std::string_view, bool>::first) != out.switches.end()) {
				out.problems.push_back(std::format("line {}: {} is written twice; the first stays", number, *known));
				continue;
			}
			out.switches.emplace_back(*known, *answer);
		}
		return out;
	}

	// a part is on unless the file switches it off
	[[nodiscard]] inline bool IsOn(const Read& a_read, std::string_view a_module) noexcept
	{
		const auto it = std::ranges::find(a_read.switches, a_module, &std::pair<std::string_view, bool>::first);
		return it == a_read.switches.end() || it->second;
	}

	// section [Mods]: one line per mod that named itself to the plugin interface or the script functions, `Some Mod = off`. Any
	// name is taken (the interface judges names when they come); each name once, in the file's order
	struct Users
	{
		std::vector<std::pair<std::string, bool>> switches{};
		std::vector<std::string>                  problems{};
	};

	[[nodiscard]] inline Users ParseUsers(std::string_view a_text)
	{
		Users       out;
		bool        ours = false;
		std::size_t number = 0;
		if (a_text.starts_with("\xEF\xBB\xBF")) {
			a_text.remove_prefix(3);
		}
		while (!a_text.empty()) {
			const auto end = a_text.find('\n');
			auto       line = a_text.substr(0, end);
			a_text.remove_prefix(end == std::string_view::npos ? a_text.size() : end + 1);
			++number;
			line = Trim(line.substr(0, line.find_first_of(";#")));
			if (line.empty()) {
				continue;
			}
			if (line.front() == '[' && line.back() == ']') {
				ours = Same(Trim(line.substr(1, line.size() - 2)), "Mods");
				continue;
			}
			if (!ours) {
				continue;
			}
			const auto eq = line.find('=');
			if (eq == std::string_view::npos) {
				out.problems.push_back(std::format("line {}: no = on this line", number));
				continue;
			}
			const auto key = Trim(line.substr(0, eq));
			const auto answer = OnOff(Trim(line.substr(eq + 1)));
			if (key.empty()) {
				out.problems.push_back(std::format("line {}: no mod's name before the =", number));
				continue;
			}
			if (!answer) {
				out.problems.push_back(std::format("line {}: {} is neither on nor off; it stays on", number, key));
				continue;
			}
			if (std::ranges::any_of(out.switches, [key](const auto& a_line) { return Same(a_line.first, key); })) {
				out.problems.push_back(std::format("line {}: {} is written twice; the first stays", number, key));
				continue;
			}
			out.switches.emplace_back(std::string(key), *answer);
		}
		return out;
	}

	// a mod is on unless the file switches it off; its name in any case, spaces around it left out
	[[nodiscard]] inline bool IsOn(const Users& a_users, std::string_view a_name) noexcept
	{
		const auto name = Trim(a_name);
		const auto it = std::ranges::find_if(a_users.switches, [name](const auto& a_line) { return Same(a_line.first, name); });
		return it == a_users.switches.end() || it->second;
	}

	// the whole file, every part with its switch and every line the file held for a part this core does not have (Read::others),
	// then every mod that named itself with its own
	[[nodiscard]] inline std::string Text(std::span<const std::pair<std::string_view, bool>> a_switches,
		std::span<const std::pair<std::string, bool>> a_users = {}, std::span<const std::pair<std::string, bool>> a_others = {})
	{
		std::string out =
			"; Illuminated Core Framework - which parts run. Read when the game starts; a change takes hold from the next start.\n"
			"; Each line: the part's name, then on or off. The same switches are on the menu's Installed page.\n\n[Modules]\n";
		for (const auto& [module, on] : a_switches) {
			out += std::format("{} = {}\n", module, on ? "on" : "off");
		}
		for (const auto& [module, on] : a_others) {
			out += std::format("{} = {}\n", module, on ? "on" : "off");
		}
		if (!a_users.empty()) {
			out += "\n; Each mod that uses the framework through its plugin interface or script functions, then on or off.\n[Mods]\n";
			for (const auto& [name, on] : a_users) {
				out += std::format("{} = {}\n", name, on ? "on" : "off");
			}
		}
		return out;
	}
}
