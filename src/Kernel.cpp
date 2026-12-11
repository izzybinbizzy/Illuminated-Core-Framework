// Illuminated Core Framework - SKSE plugin
// Copyright (C) 2026 izzydoingit
// GPL-3.0-or-later; see the LICENSE file.
//
// What is installed: every data mod's module file (SKSE\Plugins\IlluminatedCore\Modules\<part>.json) and every MMSF manifest
// (SKSE\Plugins\*settings.json, where a mod's version and its range of the Core live) read once at post-load with the switches
// file read once at plugin load, judged by the game-free SurveyText.h, and kept for the menu, DevBench and the log. It is read that early because
// a part's hooks are written at post-load too, and only an awake part's are written. The one box waits for data load, when the
// game can show it. A switch moved in the menu is written back here.

#include "Kernel.h"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

namespace Core
{
	namespace
	{
		constexpr const char* kModules = "Data/SKSE/Plugins/IlluminatedCore/Modules";
		constexpr const char* kSwitches = "Data/SKSE/Plugins/IlluminatedCore/Settings.ini";
		// a manifest is a few lines: a file past this size is not one, and is never read whole
		constexpr std::uintmax_t kMostBytes = 64 * 1024;
		// one file per mod: a folder holding more than this is not read past it
		constexpr std::size_t kMostFiles = 64;
		// MMSF's manifests sit among every other plugin's files: only the names MMSF itself takes are opened
		// (ManifestText::MmsfName), and no more of them than this
		constexpr const char* kPlugins = "Data/SKSE/Plugins";
		constexpr std::size_t kMostMmsfFiles = 512;

		// the parts built into this version, each with the lowest data version it runs, and what a manifest may ask for by name
		constexpr std::span<const ManifestText::Known> kParts{};
		constexpr std::span<const std::string_view>    kFeatures{};
		// each part's work per moment of the session, in the order the parts wake; a part joins both lists together
		constexpr std::span<const Lifecycle::Part> kWork{};
		// the two lists are one list told twice: a part named in one and not the other, or in another place, never builds
		[[nodiscard]] consteval bool OneList()
		{
			if (kParts.size() != kWork.size()) {
				return false;
			}
			for (std::size_t i = 0; i < kParts.size(); ++i) {
				if (kParts[i].id != kWork[i].known.id) {
					return false;
				}
			}
			return true;
		}
		static_assert(OneList(), "kParts and kWork name the same parts in the same order");

		void PartFault(std::string_view a_part, Lifecycle::Moment a_moment) noexcept
		{
			// the log line itself may throw (low memory): never out of a callback of the game
			try {
				SKSE::log::error("{}: its work at {} stopped by an error", a_part, Lifecycle::NameOf(a_moment));
			} catch (...) {
			}
		}

		// Settings.ini as it was read once at plugin load: both of its sections come from these same bytes, so a file locked at one
		// read and free at a later one can never pass for whole while one section of it was never seen
		struct Image
		{
			std::optional<std::string> text;
			// a file is there (or could not even be looked at): one that could not be read is never written over
			bool there{ false };
		};

		struct State
		{
			std::mutex                                     lock;
			std::shared_ptr<const SurveyText::Survey>      survey{ std::make_shared<const SurveyText::Survey>() };
			std::vector<std::pair<std::string_view, bool>> switches;
			// the [Mods] switches: as the file had them at this start (what runs now), and as the next start will have them
			SwitchesText::Users usersAtStart;
			SwitchesText::Users users;
			// the [Modules] lines naming a part this core does not have, as the file had them: written back by every save
			std::vector<std::pair<std::string, bool>> otherParts;
			// the file read at plugin load, until the survey takes it; none when that read failed
			std::optional<Image> atLoad;
			// the one box's text, kept from the survey until the game can show it
			std::string box;
			// kNone only once the plugin-load read took the file whole or found none and kept everything it read: a read that failed,
			// or none at all, keeps every save off for the session, and a survey that failed turns it off with its own reason
			SaveBlock block{ SaveBlock::kUnread };
			bool      saveQueued{ false };
			SaveState save{ SaveState::kNone };
			// counts every switch moved: a save's end speaks for the file only when no switch moved after the change it wrote
			std::uint64_t change{ 0 };
		};

		[[nodiscard]] State& Get()
		{
			static State state;
			return state;
		}

		// a path's text as UTF-8 bytes in a plain string
		[[nodiscard]] std::string Bytes(const std::filesystem::path& a_path)
		{
			const auto text = a_path.generic_u8string();
			return { reinterpret_cast<const char*>(text.data()), text.size() };
		}

		// a small file's whole text, or nothing when it is missing, too large or cannot be read
		[[nodiscard]] std::optional<std::string> FileText(const std::filesystem::path& a_path)
		{
			std::error_code ec;
			const auto      size = std::filesystem::file_size(a_path, ec);
			if (ec) {
				return std::nullopt;
			}
			// the box says only "could not be read": the log says why, so the one who made the file can find it
			if (size > kMostBytes) {
				SKSE::log::warn("{} is {} KB, past the {} KB a file of the core may be: it is not read", Bytes(a_path), size / 1024, kMostBytes / 1024);
				return std::nullopt;
			}
			std::ifstream in(a_path, std::ios::binary);
			if (!in) {
				return std::nullopt;
			}
			std::string text(static_cast<std::size_t>(size), '\0');
			in.read(text.data(), static_cast<std::streamsize>(text.size()));
			if (static_cast<std::uintmax_t>(in.gcount()) != size) {
				return std::nullopt;
			}
			return text;
		}

		// a name with the extension .json, in any case (".json" alone is a name with no extension, as std::filesystem reads it),
		// read on the name as Windows holds it (no text made of it)
		[[nodiscard]] bool JsonName(std::wstring_view a_name) noexcept
		{
			constexpr std::wstring_view kEnding = L".json";
			if (a_name.size() <= kEnding.size()) {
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

		// every *.json of the Modules folder (the ending in any case), by name so two starts read them in one order; a_leftOut
		// counts the ones past the most a start reads; a_unread is set when the folder is there but its listing stopped on an error
		[[nodiscard]] std::vector<SurveyText::File> ReadManifests(std::size_t& a_leftOut, bool& a_unread)
		{
			std::vector<SurveyText::File> out;
			std::error_code               ec;
			// no Modules folder at all is no mod installed, asked plainly: a missing folder seen through a virtual file system
			// (MO2) can fail the listing with a code other than "no such file", and that is no folder, not one that could not be opened
			if (const bool there = std::filesystem::exists(kModules, ec); !there && !ec) {
				return out;
			}
			std::filesystem::directory_iterator it(kModules, ec);
			if (ec) {
				a_unread = true;
				return out;
			}
			for (const std::filesystem::directory_iterator end; !ec && it != end; it.increment(ec)) {
				const auto& path = it->path();
				// the ending judged on the name as Windows holds it: a name that cannot be turned to text (a lone UTF-16 half) would
				// throw out of the whole survey there, and one such file would keep every part off
				if (!JsonName(path.filename().native())) {
					continue;
				}
				// its own error: one entry that cannot be looked at must not end the read of the folder
				std::error_code entry;
				const bool      file = it->is_regular_file(entry);
				if (!entry && !file) {
					continue;
				}
				if (out.size() >= kMostFiles) {
					++a_leftOut;
					continue;
				}
				// a name that cannot be turned to text goes on unnamed and unread: the survey names it "A file in the Modules folder"
				std::string name;
				try {
					name = Bytes(path.filename());
				} catch (...) {
					out.push_back({ {}, std::nullopt });
					continue;
				}
				// an entry that could not be looked at goes on as a file that could not be read, so it is named
				out.push_back({ std::move(name), entry ? std::nullopt : FileText(path) });
			}
			// the listing ended on an error and not at its end: what it did reach is still judged, and the survey says so
			a_unread = static_cast<bool>(ec);
			std::ranges::sort(out, {}, &SurveyText::File::name);
			return out;
		}

		// every MMSF manifest of SKSE\Plugins: each file MMSF itself takes for one (ManifestText::MmsfName, judged on the name as
		// Windows holds it, so no other mod's file name is turned to text first) read and parsed one at a time, so only the
		// manifests are kept, never the texts. A file that is no MMSF manifest is passed over as MMSF passes it over, and nothing of
		// another mod's file is ever named as a fault: a manifest the core cannot judge by keeps its id and the reason, which only a
		// module naming that id shows. a_unread is set when the folder's listing stopped on an error; a_leftOut counts the manifests
		// past the most a start reads
		[[nodiscard]] std::vector<ManifestText::Mmsf> ReadMmsf(bool& a_unread, std::size_t& a_leftOut)
		{
			std::vector<ManifestText::Mmsf>     out;
			std::error_code                     ec;
			std::filesystem::directory_iterator it(kPlugins, ec);
			if (ec) {
				a_unread = true;
				return out;
			}
			std::size_t opened = 0;
			for (const std::filesystem::directory_iterator end; !ec && it != end; it.increment(ec)) {
				if (!ManifestText::MmsfName(it->path().filename().native())) {
					continue;
				}
				// a name that cannot be turned to text is passed over alone: it never stops the look
				std::string name;
				try {
					name = Bytes(it->path().filename());
				} catch (...) {
					SKSE::log::info("MMSF: a file in {} whose name cannot be turned to text is passed over", kPlugins);
					continue;
				}
				// its own error: one entry that cannot be looked at is logged and the read of the folder goes on (plugin coding.md
				// section 3); a mod whose manifest it was then stays off as one whose manifest is missing
				std::error_code entry;
				const bool      file = it->is_regular_file(entry);
				if (entry) {
					SKSE::log::info("MMSF: {} could not be looked at, so it is not read", name);
					continue;
				}
				if (!file) {
					continue;
				}
				if (opened == kMostMmsfFiles) {
					++a_leftOut;
					continue;
				}
				++opened;
				// other plugins' settings files end this way too, and some are large: a file past the size a manifest can be is passed
				// over as no manifest (one line in the log), never read, and never logged as a fault
				if (const auto size = it->file_size(entry); !entry && size > kMostBytes) {
					SKSE::log::info("MMSF: {} is {} KB, past the {} KB an MMSF manifest the core reads may be: passed over", name, size / 1024, kMostBytes / 1024);
					continue;
				}
				const auto text = FileText(it->path());
				if (!text) {
					SKSE::log::info("MMSF: {} could not be read, so it is not read as a manifest", name);
					continue;
				}
				auto read = ManifestText::ParseMmsf(*text);
				if (!read.mmsf) {
					continue;
				}
				if (!read.mmsf->problem.empty()) {
					SKSE::log::debug("MMSF: {} ({}) is kept, though the core cannot judge by it: {}", name, read.mmsf->id, read.problem);
				}
				out.push_back(std::move(*read.mmsf));
			}
			if (ec) {
				a_unread = true;
			}
			if (a_leftOut > 0) {
				SKSE::log::warn("MMSF: {} holds more than {} files MMSF takes for manifests (*settings.json): {} are not read", kPlugins,
					kMostMmsfFiles, a_leftOut);
			}
			return out;
		}

		// a save's end: it speaks for the file only when no switch moved after the change it wrote (a newer change is still to come,
		// or could not reach the main thread and stays failed); a failure is kept until a later save gets through
		void SaveEnded(bool a_ok, std::uint64_t a_change)
		{
			auto&            state = Get();
			std::scoped_lock l{ state.lock };
			if (a_change == state.change) {
				state.save = a_ok ? SaveState::kSaved : SaveState::kFailed;
			}
		}

		// a text written in text mode (each line end two bytes on the disk): 0, or the cause of the first step that failed - EIO when
		// a step failed and the C runtime gave no cause
		[[nodiscard]] int WriteText(const std::string& a_path, std::string_view a_text)
		{
			std::FILE* file = nullptr;
			if (const errno_t opened = fopen_s(&file, a_path.c_str(), "w"); opened != 0 || !file) {
				return opened != 0 ? opened : EIO;
			}
			errno = 0;
			const bool whole = std::fwrite(a_text.data(), 1, a_text.size(), file) == a_text.size();
			int        cause = whole ? 0 : (errno != 0 ? errno : EIO);
			errno = 0;
			if (std::fclose(file) != 0 && cause == 0) {
				cause = errno != 0 ? errno : EIO;
			}
			return cause;
		}

		// written beside the file and moved over it: a crash or a full disk mid-write leaves the old file, never half of one.
		// a_change is the change the text is taken at, set before anything can fail, so the caller can end a stopped save with it
		void WriteSwitches(std::uint64_t& a_change)
		{
			// the file is written as text, so each line's end goes to the disk as two bytes (CR LF): its size is counted that way
			const auto  onDisk = [](const std::string& a_text) { return a_text.size() + static_cast<std::size_t>(std::ranges::count(a_text, '\n')); };
			std::string text;
			{
				auto&            state = Get();
				std::scoped_lock l{ state.lock };
				state.saveQueued = false;
				a_change = state.change;
				// a save queued before a survey that failed: the parts' lines were never taken in, and the file is left as it was
				if (state.block != SaveBlock::kNone) {
					state.save = SaveState::kRefused;
					return;
				}
				text = SwitchesText::Text(state.switches, state.users.switches, state.otherParts);
				// the kept lines of parts this core does not have are the player's at most: they never cost a save of this core's own
				// switches. A file that would pass the size the next start reads goes without them, said once in the log
				if (onDisk(text) > kMostBytes && !state.otherParts.empty()) {
					SKSE::log::warn(
						"switches: {} lines of parts this core does not have are left out of {}, or it would pass the {} KB the next "
						"start reads",
						state.otherParts.size(), kSwitches, kMostBytes / 1024);
					state.otherParts.clear();
					text = SwitchesText::Text(state.switches, state.users.switches);
				}
			}
			// the reader at the next start takes no file past kMostBytes: one written larger would lose every switch in it there
			const auto bytes = onDisk(text);
			if (bytes > kMostBytes) {
				SKSE::log::warn("switches: {} would be {} KB, past the {} KB the next start reads - the file is left as it was", kSwitches,
					bytes / 1024, kMostBytes / 1024);
				SaveEnded(false, a_change);
				return;
			}
			const std::string tmp = std::string(kSwitches) + ".tmp";
			std::error_code   ec;
			std::filesystem::create_directories(std::filesystem::path(kSwitches).parent_path(), ec);
			// through the C runtime's own file in text mode: each step that fails hands back its cause (a full disk, no permission),
			// and the log names it - a stream says only that it failed
			if (const int cause = WriteText(tmp, text); cause != 0) {
				SKSE::log::warn("switches: {} could not be written ({})", kSwitches, std::generic_category().message(cause));
				std::filesystem::remove(tmp, ec);
				SaveEnded(false, a_change);
				return;
			}
			if (std::filesystem::rename(tmp, kSwitches, ec); ec) {
				SKSE::log::warn("switches: {} could not be replaced ({})", kSwitches, ec.message());
				std::filesystem::remove(tmp, ec);
				SaveEnded(false, a_change);
				return;
			}
			SaveEnded(true, a_change);
		}

		// the main-thread task: a save stopped part way is no save - said so for the change it was writing, and the error goes on
		// to the task's own guard
		void SaveSwitches()
		{
			std::uint64_t change = 0;
			try {
				WriteSwitches(change);
			} catch (...) {
				SaveEnded(false, change);
				throw;
			}
		}
	}

	ManifestText::Version VersionNow()
	{
		const auto* declared = SKSE::PluginDeclaration::GetSingleton();
		if (!declared) {
			return {};
		}
		const auto version = declared->GetVersion();
		return { { version.major(), version.minor(), version.patch() } };
	}

	std::span<const ManifestText::Known> Parts()
	{
		return kParts;
	}

	namespace
	{
		// the files read and judged; throws when a read does (low memory, a path that cannot be turned to text)
		[[nodiscard]] std::shared_ptr<const SurveyText::Survey> Surveyed()
		{
			std::size_t leftOut = 0;
			bool        folderUnread = false;
			const auto  files = ReadManifests(leftOut, folderUnread);
			bool        mmsfUnread = false;
			std::size_t mmsfLeftOut = 0;
			const auto  mmsf = files.empty() ? std::vector<ManifestText::Mmsf>{} : ReadMmsf(mmsfUnread, mmsfLeftOut);
			// MMSF's own plugin, by the file name its download installs (00_MMSF.dll, read off its Nexus download in his MO2): every
			// SKSE plugin is loaded before post-load, so one that is not there now did not load
			const bool mmsfRuns = REX::W32::GetModuleHandleW(L"00_MMSF.dll") != nullptr;
			// the [Modules] section from the same bytes the [Mods] section came from at plugin load (Image); a read that failed then
			// leaves no bytes, and the file counts as one that could not be read
			std::optional<Image> image;
			{
				auto&            state = Get();
				std::scoped_lock l{ state.lock };
				image = std::move(state.atLoad);
				state.atLoad.reset();
			}
			if (!image) {
				SKSE::log::warn("switches: {} was not read at plugin load - every part runs and no switch is saved this session", kSwitches);
			}
			const auto& read = image ? image->text : std::optional<std::string>{};
			// no file is every switch on; a file that is there and cannot be read is said so and never written over
			const bool wide = read && SwitchesText::Wide(*read);
			const bool unread = !image || wide || (!read && image->there);
			// a UTF-16 file reads as no switch at all, every part on and no word why: it is a file that could not be read instead
			const auto switches = wide ? std::string{} : read.value_or(std::string{});
			// an old version's plugin or files are looked for per part; no part is built in yet
			auto survey = std::make_shared<const SurveyText::Survey>(
				SurveyText::Look({ files, switches, kParts, VersionNow(), kFeatures, {}, unread, leftOut, folderUnread, mmsf, mmsfUnread, mmsfRuns, mmsfLeftOut }));
			if (survey->rows.empty()) {
				SKSE::log::info("{}", survey->filesFound ? "no file of the Modules folder could be used: nothing runs" :
														   "no mod that needs Illuminated Core Framework is installed: nothing runs");
			}
			for (const auto& row : survey->rows) {
				SKSE::log::info("{}: {}", SurveyText::Named(row),
					row.state == SurveyText::State::kRuns ? "its part runs" : row.state == SurveyText::State::kSwitchedOff ? "switched off in Settings.ini" :
																															 "stays off");
			}
			return survey;
		}
	}

	void ReadUserSwitches()
	{
		Image           image;
		std::error_code ec;
		image.text = FileText(kSwitches);
		// a file that cannot even be looked at counts as there: an error of exists() must never let a move in the menu write over it
		image.there = image.text || std::filesystem::exists(kSwitches, ec) || ec;
		SwitchesText::Users                       users;
		std::vector<std::pair<std::string, bool>> otherParts;
		// a UTF-16 file reads as every mod on, the way the survey takes it as a file that could not be read
		if (image.text && !SwitchesText::Wide(*image.text)) {
			users = SwitchesText::ParseUsers(*image.text);
			// the lines of parts this core does not have, kept so a save never drops a switch the player set for one
			std::vector<std::string_view> ids;
			for (const auto& part : kParts) {
				ids.push_back(part.id);
			}
			otherParts = SwitchesText::Parse(*image.text, ids).others;
			// a part's line, not a store of them: no more are carried than a Modules folder holds mods (kMostFiles)
			if (otherParts.size() > kMostFiles) {
				SKSE::log::warn("switches: {} holds {} lines of parts this core does not have; the first {} are kept", kSwitches, otherParts.size(),
					kMostFiles);
				otherParts.resize(kMostFiles);
			}
		}
		for (const auto& problem : users.problems) {
			SKSE::log::warn("Settings.ini [Mods] {}", problem);
		}
		// the same judgment as the survey's (Surveyed): a file read whole that is no UTF-16, or no file at all
		const bool       writable = image.text ? !SwitchesText::Wide(*image.text) : !image.there;
		auto&            state = Get();
		std::scoped_lock l{ state.lock };
		state.usersAtStart = users;
		state.users = std::move(users);
		state.otherParts = std::move(otherParts);
		state.atLoad = std::move(image);
		// saving goes on last: a copy above that throws (low memory) leaves it off, with [Mods] and the file's bytes never kept
		if (writable) {
			state.block = SaveBlock::kNone;
		}
	}

	void Look()
	{
		std::shared_ptr<const SurveyText::Survey> survey;
		bool                                      failed = false;
		// a look that failed is said wherever a survey shows: an empty one would read as "nothing installed"
		try {
			survey = Surveyed();
		} catch (const std::exception& e) {
			SKSE::log::error("what is installed could not be worked out ({})", e.what());
			survey = std::make_shared<const SurveyText::Survey>(SurveyText::Failed());
			failed = true;
		} catch (...) {
			SKSE::log::error("what is installed could not be worked out (an unknown error)");
			survey = std::make_shared<const SurveyText::Survey>(SurveyText::Failed());
			failed = true;
		}
		for (const auto& problem : survey->problems) {
			SKSE::log::error("{}", problem);
		}
		// at post-load every SKSE plugin is loaded, so the menu framework's module answers whether it did
		const auto menu = MenuFramework();
		if (menu == SurveyText::Menu::kMissing) {
			SKSE::log::error("{}", SurveyText::kNoMenu);
		}
		auto             box = SurveyText::BoxText(*survey, menu);
		auto&            state = Get();
		std::scoped_lock l{ state.lock };
		// the file's [Modules] section was never taken in: a save now would write the parts' lines from nothing and lose them. A
		// survey that judged the file unread keeps saving off too, whatever the plugin-load read left. A file already unread keeps
		// that reason: it is the one a restart must cure first, and DevBench's settingsFileUnread reads it
		if (failed && state.block == SaveBlock::kNone) {
			state.block = SaveBlock::kSurveyFailed;
		} else if (survey->switchesUnread && state.block == SaveBlock::kNone) {
			state.block = SaveBlock::kUnread;
		}
		state.switches = survey->switches;
		state.box = std::move(box);
		state.survey = std::move(survey);
	}

	void TellPlayer()
	{
		std::string box;
		{
			auto&            state = Get();
			std::scoped_lock l{ state.lock };
			box = std::move(state.box);
			state.box.clear();
		}
		// one box per start, shown by the game at the main menu; never a chain of them
		if (!box.empty()) {
			RE::DebugMessageBox(box.c_str());
		}
	}

	bool AnyAwake()
	{
		const auto survey = SurveyNow();
		return std::ranges::any_of(survey->rows, [](const SurveyText::Row& a_row) { return a_row.state == SurveyText::State::kRuns; });
	}

	namespace
	{
		std::atomic<std::uint32_t> gLoad{ 0 };
	}

	std::uint32_t LoadNow() noexcept
	{
		return gLoad.load(std::memory_order_acquire);
	}

	void Tell(Lifecycle::Moment a_moment, bool a_ok)
	{
		// the old world's work is stale from here: the number moves before any part is told, so a loader thread that reads it
		// after this sees the new number even while the parts still drop the old lists
		if (a_moment == Lifecycle::Moment::kPreLoadGame || a_moment == Lifecycle::Moment::kNewGame) {
			gLoad.fetch_add(1, std::memory_order_acq_rel);
		}
		Lifecycle::Run(kWork, a_moment, a_ok, [](std::string_view a_id) { return IsAwake(a_id); }, PartFault);
	}

	bool IsAwake(std::string_view a_part)
	{
		const auto survey = SurveyNow();
		return std::ranges::any_of(survey->rows,
			[a_part](const SurveyText::Row& a_row) { return a_row.state == SurveyText::State::kRuns && a_row.module == a_part; });
	}

	std::shared_ptr<const SurveyText::Survey> SurveyNow()
	{
		auto&            state = Get();
		std::scoped_lock l{ state.lock };
		return state.survey;
	}

	std::vector<std::pair<std::string_view, bool>> SwitchesNow()
	{
		auto&            state = Get();
		std::scoped_lock l{ state.lock };
		return state.switches;
	}

	namespace
	{
		// a switch was moved (under the lock): the file is written by one main-thread task, unless one is queued already or the file
		// was not read whole at the start - it may hold switches this session never saw, and is not written over. True when a task
		// is to be queued by the caller, outside the lock
		[[nodiscard]] bool NeedsSave(State& a_state)
		{
			++a_state.change;
			if (a_state.block != SaveBlock::kNone) {
				a_state.save = SaveState::kRefused;
				return false;
			}
			a_state.save = SaveState::kPending;
			if (a_state.saveQueued) {
				return false;
			}
			a_state.saveQueued = true;
			return true;
		}

		// the menu draws on the render thread and DevBench answers on its own: the file is written by one main-thread task
		void QueueSave()
		{
			const bool queued = Later("switches save", []() { SaveSwitches(); });
			if (!queued) {
				auto&            state = Get();
				std::scoped_lock l{ state.lock };
				state.saveQueued = false;
				state.save = SaveState::kFailed;
				SKSE::log::warn("switches: the change could not reach the main thread - it is kept for this session but not saved");
			}
		}
	}

	SaveState SwitchesSave()
	{
		auto&            state = Get();
		std::scoped_lock l{ state.lock };
		return state.save;
	}

	SwitchesState SwitchesLook()
	{
		auto&            state = Get();
		std::scoped_lock l{ state.lock };
		return { state.save, state.block, state.switches, state.users };
	}

	bool SetSwitch(std::string_view a_part, bool a_on)
	{
		bool save = false;
		{
			auto&            state = Get();
			std::scoped_lock l{ state.lock };
			const auto       it = std::ranges::find(state.switches, a_part, &std::pair<std::string_view, bool>::first);
			if (it == state.switches.end()) {
				return false;
			}
			it->second = a_on;
			save = NeedsSave(state);
		}
		if (save) {
			QueueSave();
		}
		return true;
	}

	bool UserRunsNow(std::string_view a_name)
	{
		auto&            state = Get();
		std::scoped_lock l{ state.lock };
		return SwitchesText::IsOn(state.usersAtStart, a_name);
	}

	bool UserNextStart(std::string_view a_name)
	{
		auto&            state = Get();
		std::scoped_lock l{ state.lock };
		return SwitchesText::IsOn(state.users, a_name);
	}

	void SetUserSwitch(std::string_view a_name, bool a_on)
	{
		bool save = false;
		{
			auto&            state = Get();
			std::scoped_lock l{ state.lock };
			// the name as the interface took it (ApiRules::JudgeName: no space at either end), the one name the file keeps
			auto&      lines = state.users.switches;
			const auto it = std::ranges::find_if(lines, [a_name](const auto& a_line) { return SwitchesText::Same(a_line.first, a_name); });
			if (it != lines.end()) {
				it->second = a_on;
			} else {
				lines.emplace_back(std::string(a_name), a_on);
			}
			save = NeedsSave(state);
		}
		if (save) {
			QueueSave();
		}
	}
}
