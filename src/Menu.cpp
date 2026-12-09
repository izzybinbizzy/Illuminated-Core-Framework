// Illuminated Core Framework - SKSE plugin
// Copyright (C) 2026 izzydoingit
// GPL-3.0-or-later; see the LICENSE file.
//
// The SKSE Menu Framework section "Illuminated Core Framework": the Installed page (each installed mod, its version, whether its part
// runs, and its switch for the next game start; then every mod that named itself to the plugin interface or the script functions,
// with its author and its own switch) and the Problems found page (every line the box at the main menu listed).
// Each mod's own pages join this section in a folder of the mod's name when its part is built in.

#ifndef WIN32_LEAN_AND_MEAN
#	define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
// the build defines it too (xmake.lua)
#	define NOMINMAX
#endif
#include "Kernel.h"

#include "Api.h"

// SKSE Menu Framework's own header (theirs, MIT): its warnings are not ours, and ours are errors (xmake.lua) - under MSVC and
// under clang-cl, which checks every file too
#pragma warning(push, 0)
#if defined(__clang__)
#	pragma clang diagnostic push
#	pragma clang diagnostic ignored "-Weverything"
#endif
#include "SKSEMenuFramework.h"
#if defined(__clang__)
#	pragma clang diagnostic pop
#endif
#pragma warning(pop)
#include "MenuStyle.h"
#include "Translation.h"

#include <algorithm>
#include <cstdint>
#include <format>
#include <string_view>
#include <utility>

namespace Core
{
	namespace
	{
		using namespace ImGuiMCP;
		using MenuStyle::Header;
		using MenuStyle::kMuted;
		using Translation::Fill;
		using Translation::T;
		namespace Icon = MenuStyle::Icon;

		// the core's own pages wear Illuminated's candle gold (his checklist 925); each mod's folder will set its own accent at the
		// top of its pages, so the core's is set again at the top of each of its own
		constexpr std::uint32_t kCandleGold = 0xFFC94D;

		// ImGui's pushes paired by scope: a throw between a push and its pop (a translated line allocates) is caught by Guarded
		// outside the page, and would leave the push on ImGui's stack for every frame after
		struct ScopedID
		{
			explicit ScopedID(int a_id) { PushID(a_id); }
			~ScopedID() { PopID(); }
			ScopedID(const ScopedID&) = delete;
			ScopedID& operator=(const ScopedID&) = delete;
		};
		struct ScopedWrap
		{
			ScopedWrap() { PushTextWrapPos(0.0f); }
			~ScopedWrap() { PopTextWrapPos(); }
			ScopedWrap(const ScopedWrap&) = delete;
			ScopedWrap& operator=(const ScopedWrap&) = delete;
		};

		// a part's state this session, in the page's words
		[[nodiscard]] const char* StateWords(SurveyText::State a_state)
		{
			switch (a_state) {
			case SurveyText::State::kRuns:
				return T("runs");
			case SurveyText::State::kSwitchedOff:
				return T("switched off");
			case SurveyText::State::kStaysOff:
			default:
				return T("stays off - the reason is on the Problems found page");
			}
		}

		// whether the switches shown are what the next start reads, said once at the top of the page while they may not be, with why
		// and what to do: a switch moved back to this session's value after a failed save differs from the file, and its own row
		// cannot show that
		void RenderSaveState(const SwitchesState& a_look, const std::vector<Api::Caller>& a_users)
		{
			if (a_look.parts.empty() && a_users.empty()) {
				return;
			}
			if (a_look.block == SaveBlock::kSurveyFailed) {
				MenuStyle::Warning(T("Switches are not saved this session: what is installed could not be worked out at this start. IlluminatedCore.log says why. Restart the game once that is fixed, then set the switches again."));
			} else if (a_look.block != SaveBlock::kNone) {
				MenuStyle::Warning(T("Switches are not saved this session: Settings.ini could not be read. IlluminatedCore.log says why. Restart the game once it can be read, then set the switches again."));
			} else if (a_look.save == SaveState::kFailed) {
				MenuStyle::Warning(T("The last switch change was not saved to Settings.ini, so the next start may not match the switches below. IlluminatedCore.log says why. Once that is fixed, moving any switch saves them all again."));
			}
		}

		// what a moved switch does at the next start, said only once Settings.ini holds it; a switch not saved points at the reason
		// at the top of the page, and one still being written says that
		void NextStartLine(const SwitchesState& a_look, bool a_on)
		{
			SameLine(0.0f, 12.0f);
			if (a_look.block != SaveBlock::kNone || a_look.save == SaveState::kFailed) {
				TextColored(MenuStyle::kBad, "%s", T("not saved - the reason is at the top of the page"));
				return;
			}
			TextColored(kMuted, "%s",
				a_look.save == SaveState::kPending ? T("being saved") : a_on ? T("on from the next game start") :
																			   T("off from the next game start"));
		}

		// every mod that uses the framework through its plugin interface or its script functions, as it named itself, each with its
		// own switch for the next game start
		void RenderUsers(const SwitchesState& a_look, const std::vector<Api::Caller>& a_users)
		{
			if (a_users.empty()) {
				return;
			}
			Header(Icon::kList, T("Mods using the framework"));
			int index = 0;
			for (const auto& user : a_users) {
				const auto label = user.author.empty() ? user.name : Fill(T("{} by {}"), user.name, user.author);
				// its own id, apart from the parts' rows above
				const ScopedID id{ 10000 + index++ };
				bool           on = SwitchesText::IsOn(a_look.users, user.name);
				if (Checkbox(label.c_str(), &on)) {
					SetUserSwitch(user.name, on);
				}
				MenuStyle::Tip(T("Off, this mod cannot use Illuminated Core Framework. A change takes hold from the next game start."));
				SameLine(0.0f, 12.0f);
				TextColored(kMuted, "%s", user.off ? T("switched off") : T("runs"));
				if (on == user.off) {
					NextStartLine(a_look, on);
				}
			}
		}

		void RenderInstalled()
		{
			MenuStyle::gTheme = MenuStyle::MakeTheme(kCandleGold);
			MenuStyle::Page page;
			const auto      survey = SurveyNow();
			// the switches, the save's state and why saving is off, from one look: the survey alone does not say whether Settings.ini
			// was read whole
			const auto  look = SwitchesLook();
			const auto& switches = look.parts;
			// every mod using the interface, read once for the page
			const auto users = Api::Callers();

			Header(Icon::kList, T("Installed"));
			TextColored(kMuted, "%s", Fill(T("Illuminated Core Framework {}"), ManifestText::Shown(VersionNow())).c_str());
			RenderSaveState(look, users);
			if (survey->rows.empty()) {
				// nothing installed, or files that could not be used: the second is sent on to the page that says why. A mod that uses
				// the framework only through its interface has no part, and is listed below
				MenuStyle::Note(survey->filesFound ? T("No mod's part runs. What was wrong when the game started is on the Problems found page.") :
								!users.empty()     ? T("No mod's part is installed. The mods below use the framework directly.") :
													 T("No mod that needs Illuminated Core Framework is installed. Nothing runs."));
				RenderUsers(look, users);
				return;
			}
			int index = 0;
			for (const auto& row : survey->rows) {
				const auto name = std::format("{} {}", row.title, ManifestText::Shown(row.dataVersion));
				const auto it = std::ranges::find(switches, std::string_view(row.module), &std::pair<std::string_view, bool>::first);
				// each row its own id: two mods may carry one name
				const ScopedID id{ index++ };
				// a part this core does not have, and one named by two files, carry no switch
				const bool switchable = row.known && !row.twice && it != switches.end();
				bool       on = switchable && it->second;
				if (!switchable) {
					MenuStyle::Status(false, name.c_str());
				} else {
					if (Checkbox(name.c_str(), &on)) {
						static_cast<void>(SetSwitch(row.module, on));
					}
					MenuStyle::Tip(T("Off, this mod's part of Illuminated Core Framework does not run. A change takes hold from the next game start."));
				}
				SameLine(0.0f, 12.0f);
				TextColored(row.state == SurveyText::State::kStaysOff ? MenuStyle::kBad : kMuted, "%s", StateWords(row.state));
				// what the next start does, only where it differs from this session. A switch not saved (Kernel.cpp SetSwitch) leaves
				// the next start as it was: the line says so, and the top of the page says why and what to do
				if (switchable && on != (row.state != SurveyText::State::kSwitchedOff)) {
					NextStartLine(look, on);
				}
			}
			RenderUsers(look, users);
		}

		void RenderProblems()
		{
			MenuStyle::gTheme = MenuStyle::MakeTheme(kCandleGold);
			MenuStyle::Page page;
			const auto      survey = SurveyNow();

			Header(Icon::kList, T("Problems found"));
			if (survey->problems.empty()) {
				MenuStyle::Note(T("No problem was found when the game started."));
				return;
			}
			MenuStyle::Note(T("Found when the game started. The same lines are in IlluminatedCore.log."));
			const ScopedWrap wrap;
			for (const auto& problem : survey->problems) {
				Bullet();
				SameLine();
				TextUnformatted(problem.c_str());
			}
		}

		// SKSE Menu Framework calls these from its own DLL on the render thread: nothing may be thrown back across
		void __stdcall Installed()
		{
			Guarded("menu page Installed", [] { RenderInstalled(); });
		}

		void __stdcall Problems()
		{
			Guarded("menu page Problems found", [] { RenderProblems(); });
		}
	}

	SurveyText::Menu MenuFramework()
	{
		if (REL::Module::IsVR()) {
			return SurveyText::Menu::kNoneOnVr;
		}
		// its loaded module is the answer: its file being there is not enough (a framework that did not load takes every registration
		// and does nothing with it), and a file look can throw. Windows is asked each time, from any thread, and nothing is kept: the
		// framework header's own module cache is written by whoever asks first, so only the main thread's registration touches it
		return ::GetModuleHandleW(L"SKSEMenuFramework") ? SurveyText::Menu::kLoaded : SurveyText::Menu::kMissing;
	}

	void RegisterMenu()
	{
		switch (MenuFramework()) {
		case SurveyText::Menu::kNoneOnVr:
			SKSE::log::info("menu: SKSE Menu Framework has no Skyrim VR version, so there is no menu; Settings.ini applies");
			return;
		case SurveyText::Menu::kMissing:
			// the post-load survey already logged it and put it in the box (Kernel.cpp Look)
			SKSE::log::error("menu: no menu, since SKSE Menu Framework did not load; Settings.ini still applies");
			return;
		default:
			break;
		}
		SKSEMenuFramework::SetSection(Translation::MenuName("Illuminated Core Framework"));
		SKSEMenuFramework::AddSectionItem(Translation::MenuName("Installed"), Installed);
		SKSEMenuFramework::AddSectionItem(Translation::MenuName("Problems found"), Problems);
		SKSE::log::info("menu: the section Illuminated Core Framework added to SKSE Menu Framework {}", SKSEMenuFramework::GetMenuFrameworkVersion());
	}
}
