// OpenBFME. GPL-3.0.
// The reinforcement banners of a War of the Ring battle stand aside for a long spell book (RW 0x93158F -> 0x61637E, BFME2 0x92AB33 -> 0x616670). The in-memory
// movie records what the window tells it.

#include "doctest.h"
#include "AptPlayerTestUtil.h"
#include "GameClient/GUI/AptEditionRules.h"
#include "GameClient/GUI/AptScreens/AptBannerUI.h"
#include "GameClient/GUI/AptScreens/AptPalantir.h"
#include "GameClient/GUI/Shell/Shell.h"
#include "GameClient/GUI/ShellEnvironment.h"
#include "GameClient/GUI/ShellServices.h"

#include <array>
#include <memory>
#include <string>
#include <vector>

namespace
{
using namespace apttest;
using Offsets = std::array<float, 4>;
constexpr GameEdition kRotwk = GameEdition::RotWK201;
constexpr GameEdition kBfme2 = GameEdition::BFME2_106;

struct BannerRig
{
	MemorySource source;
	RecordingShellServices services;
	ShellEnvironment environment;
	AptScreenFactoryTable factories;
	std::unique_ptr<WindowManager> windows;
	std::unique_ptr<Shell> shell;
	std::unique_ptr<AptBannerUI> banners;
	std::vector<std::string> sent; // "slot" then "offset" of each SetBannerXOffset

	explicit BannerRig(GameEdition edition, int armies = 4)
	{
		TestMovie level0;
		level0.setRootFrames({ {} });
		source.add("AptLevel0", level0);
		TestMovie movie;
		movie.addCharacter(0);
		const auto script = program(movie, [](Asm &a) {
			a.defineFunction("AddBanner", { "slot", "flag", "glow" }, [](Asm &) {});
			a.defineFunction("SetBannerXOffset", { "slot", "offset" }, [](Asm &f) {
				f.pushString("FSCommand:BannerTest::Sent").getStringVar("slot").opU8(APT_OP_GETURL2, 0);
				f.pushString("FSCommand:BannerTest::Sent").getStringVar("offset").opU8(APT_OP_GETURL2, 0);
			});
		});
		movie.setRootFrames({ { movie.addActionItem(script) } });
		source.add("BannerUI", movie);
		source.add("Palantir", level0);
		windows = std::make_unique<WindowManager>(source, services);
		shell = std::make_unique<Shell>(*windows, factories, services, environment);
		windows->registerCommand("BannerTest::Sent", [this](const std::string &value) { sent.push_back(value); });
		windows->init();
		banners = std::make_unique<AptBannerUI>(*windows, *shell, std::vector<AptBannerUI::Banner>((size_t)armies), edition);
		windows->update(33);
		windows->update(33);
	}
	void open() { REQUIRE(windows->invokeCallback("AptBannerUI::OnInitialized", "")); }
	std::vector<std::string> powers(int count)
	{
		sent.clear();
		banners->setSpellBookPowers(count);
		return sent;
	}
};
using Sent = std::vector<std::string>;
} // namespace

TEST_CASE("banner offsets: the rows of both games' tables and the numbers of powers where they change (RW 0xC7F3B8, BFME2 0xC6843C)")
{
	using AptEditionRules::bannerXOffsets;
	const Offsets none{ 0, 0, 0, 0 };
	CHECK(bannerXOffsets(kRotwk, 0) == none);
	CHECK(bannerXOffsets(kRotwk, 5) == none);
	CHECK(bannerXOffsets(kRotwk, 6) == Offsets{ 0, 0, 60, 0 });
	CHECK(bannerXOffsets(kRotwk, 7) == Offsets{ 0, 0, 60, 0 });
	CHECK(bannerXOffsets(kRotwk, 8) == Offsets{ 0, 60, 60, 0 });
	CHECK(bannerXOffsets(kRotwk, 9) == Offsets{ 0, 60, 60, 0 });
	CHECK(bannerXOffsets(kRotwk, 10) == Offsets{ 60, 60, 60, 0 });
	CHECK(bannerXOffsets(kRotwk, 15) == Offsets{ 60, 60, 60, 0 });
	CHECK(bannerXOffsets(kRotwk, 16) == Offsets{ 60, 60, 102, 0 });
	CHECK(bannerXOffsets(kRotwk, 17) == Offsets{ 60, 60, 102, 0 });
	CHECK(bannerXOffsets(kRotwk, 18) == Offsets{ 60, 102, 102, 0 });
	CHECK(bannerXOffsets(kRotwk, 19) == Offsets{ 60, 102, 102, 0 });
	CHECK(bannerXOffsets(kRotwk, 20) == Offsets{ 102, 102, 102, 0 });
	CHECK(bannerXOffsets(kRotwk, 24) == Offsets{ 102, 102, 102, 0 });
	CHECK(bannerXOffsets(kBfme2, 0) == none);
	CHECK(bannerXOffsets(kBfme2, 6) == none);
	CHECK(bannerXOffsets(kBfme2, 7) == Offsets{ 0, 60, 0, 0 });
	CHECK(bannerXOffsets(kBfme2, 8) == Offsets{ 0, 60, 0, 0 });
	CHECK(bannerXOffsets(kBfme2, 9) == Offsets{ 60, 60, 0, 0 });
	CHECK(bannerXOffsets(kBfme2, 17) == Offsets{ 60, 60, 0, 0 });
	CHECK(bannerXOffsets(kBfme2, 18) == Offsets{ 60, 102, 0, 0 });
	CHECK(bannerXOffsets(kBfme2, 19) == Offsets{ 60, 102, 0, 0 });
	CHECK(bannerXOffsets(kBfme2, 20) == Offsets{ 102, 102, 0, 0 });
	CHECK(bannerXOffsets(kBfme2, 24) == Offsets{ 102, 102, 0, 0 });
}

TEST_CASE("banner offsets: the movie hears a banner's offset when it changes, and only then (RW 0x61637E)")
{
	BannerRig r(kRotwk);
	r.open();
	CHECK(r.sent.empty()); // nothing to move
	CHECK(r.powers(5).empty());
	CHECK(r.powers(6) == Sent{ "2", "60" });
	CHECK(r.powers(7).empty());
	CHECK(r.powers(10) == Sent{ "0", "60", "1", "60" });
	CHECK(r.powers(20) == Sent{ "0", "102", "1", "102", "2", "102" });
	CHECK(r.powers(0) == Sent{ "0", "0", "1", "0", "2", "0" });

	BannerRig two(kBfme2);
	two.open();
	CHECK(two.powers(6).empty());
	CHECK(two.powers(7) == Sent{ "1", "60" });
	CHECK(two.powers(20) == Sent{ "0", "102", "1", "102" });
}

TEST_CASE("banner offsets: a window that opens beside a long spell book moves its banners once its movie is ready")
{
	BannerRig r(kRotwk, 2);
	CHECK(r.powers(8).empty()); // the movie is not ready
	r.open();
	CHECK(r.sent == Sent{ "1", "60" }); // two armies, two banners
}

TEST_CASE("banner offsets: the spell book counts the powers it shows, none before it is up")
{
	BannerRig r(kRotwk);
	AptPalantir palantir(*r.windows, *r.shell);
	r.windows->update(33);
	CHECK(palantir.spellBookPowers() == 0);
	const std::vector<AptPalantir::SpellSlot> nine(9);
	REQUIRE(r.windows->invokeCallback("OnAptInGameSpellBookLoaded", "SpellBookUI"));
	palantir.syncSpellBook(nine);
	CHECK(palantir.spellBookPowers() == 0); // loaded, not shown yet
	REQUIRE(r.windows->invokeCallback("OnAptInGameSpellBookShown", ""));
	palantir.syncSpellBook(nine);
	CHECK(palantir.spellBookPowers() == 9);
	palantir.syncSpellBook(std::vector<AptPalantir::SpellSlot>(30));
	CHECK(palantir.spellBookPowers() == AptPalantir::kSpellSlots);
	REQUIRE(r.windows->invokeCallback("OnAptInGameSpellBookShown", ""));
	CHECK(palantir.spellBookPowers() == 0);
}
