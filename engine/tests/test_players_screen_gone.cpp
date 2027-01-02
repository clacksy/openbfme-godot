// OpenBFME. GPL-3.0.
// The Status page of the players screen in a network game: a player whose connection is gone is "gone", whether it left or was dropped (RW 0x915D0B .. 0x915D66,
// TheNetwork vslot 0xCC RW 0x65DCE3; BFME2 0x90FA1E), and the colours of the observer and the random definitions (RW 0x783171).

#include "doctest.h"

#include "GameClient/GUI/GameTextSource.h"
#include "GameClient/GUI/PlayerStatusInfo.h"
#include "GameClient/GUI/Skirmish/SkirmishSetup.h"
#include "GameNetwork/Network.h"

#include <array>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace
{
// three players on a network in memory; a datagram arrives at once, one of a silent player nowhere
struct ThreePlayers
{
	struct Link : NetTransport
	{
		ThreePlayers *game = nullptr;
		int slot = 0;
		std::deque<std::pair<int, std::vector<std::uint8_t>>> inbox;
		bool sendTo(int to, const std::vector<std::uint8_t> &bytes, std::string *) override
		{
			if (game->silent != slot && game->silent != to)
			{
				game->links[(size_t)to].inbox.push_back({ slot, bytes });
			}
			return true;
		}
		bool receive(int &from, std::vector<std::uint8_t> &bytes) override
		{
			if (inbox.empty())
			{
				return false;
			}
			from = inbox.front().first;
			bytes = std::move(inbox.front().second);
			inbox.pop_front();
			return true;
		}
		std::uint64_t lastHeardFrom(int from) const override { return game->silent == from ? game->silentSince : game->clock; }
	};
	std::array<Link, 3> links;
	std::array<std::unique_ptr<Network>, 3> nets;
	std::array<UnsignedInt, 3> frames{};
	std::uint64_t clock = 1000, silentSince = 0;
	int silent = -1;

	ThreePlayers()
	{
		for (int i = 0; i < 3; ++i)
		{
			links[(size_t)i].game = this;
			links[(size_t)i].slot = i;
			NetworkConfig c;
			c.localSlot = i;
			for (int s = 0; s < 3; ++s)
			{
				c.slotPlayerIndex[(size_t)s] = 10 + s;
				c.slotNames[(size_t)s] = u"Player" + std::u16string(1, (char16_t)(u'0' + s));
			}
			c.runAhead = 2;
			c.crcInterval = 0;
			c.settings.disconnectTime = 1000;
			c.settings.playerTimeoutTime = 6000;
			nets[(size_t)i] = std::make_unique<Network>(c, links[(size_t)i]);
			nets[(size_t)i]->setClock([this] { return clock; });
		}
		for (auto &net : nets)
		{
			net->sendLoadComplete();
		}
	}
	void silence(int slot)
	{
		silent = slot;
		silentSince = clock;
	}
	void run(int ticks)
	{
		for (int t = 0; t < ticks; ++t, clock += 200)
		{
			for (int i = 0; i < 3; ++i)
			{
				if (i == silent)
				{
					continue;
				}
				Network &net = *nets[(size_t)i];
				CommandList pending;
				net.update(frames[(size_t)i], pending);
				if (net.isFrameReady(frames[(size_t)i]) && net.allowedToContinue(frames[(size_t)i]))
				{
					CommandList out;
					net.relayCommands(frames[(size_t)i], out);
					++frames[(size_t)i];
				}
			}
		}
	}
	// what slot 0's players screen is told of slots 0 .. 2
	std::vector<bool> connected() const
	{
		return { playerStatusConnected(nets[0].get(), 0), playerStatusConnected(nets[0].get(), 1), playerStatusConnected(nets[0].get(), 2) };
	}
};

// every label is its own text
class Labels : public GameTextSource
{
public:
	bool fetch(const std::string &label, std::u16string &out) const override
	{
		out.assign(label.begin(), label.end());
		return true;
	}
};

class NoSetup : public SkirmishSetupSource
{
public:
	std::vector<SkirmishFaction> fac;
	std::vector<SkirmishColor> col;
	std::vector<MapCacheEntry> map;
	std::vector<int> cash;
	const std::vector<SkirmishFaction> &factions() const override { return fac; }
	const std::vector<SkirmishColor> &colors() const override { return col; }
	const std::vector<MapCacheEntry> &maps() const override { return map; }
	int defaultStartingCash() const override { return 0; }
	const std::vector<int> &startingCashChoices() const override { return cash; }
	int mapContentsMask(const MapCacheEntry &) const override { return 0; }
	bool fileExists(const std::string &) const override { return false; }
	bool hasFileSystem() const override { return true; }
};
using Connected = std::vector<bool>;
} // namespace

TEST_CASE("players screen: a player who left the network game, and one who was dropped, are no longer connected (RW 0x65DCE3)")
{
	ThreePlayers g;
	g.run(20);
	REQUIRE(g.frames[0] == g.frames[1]);
	CHECK(g.connected() == Connected{ true, true, true });
	g.nets[1]->leave(g.frames[1]);
	g.run(20);
	CHECK(!g.nets[0]->isDisconnected(1)); // it left: nobody dropped it
	CHECK(g.connected() == Connected{ true, false, true });

	ThreePlayers crash;
	crash.run(20);
	crash.silence(2);
	crash.run(200);
	CHECK(crash.nets[0]->isDisconnected(2));
	CHECK(crash.connected() == Connected{ true, true, false });
}

TEST_CASE("players screen: without a network, and for a slot that is no network player's, nobody is gone")
{
	CHECK(playerStatusConnected(nullptr, 1));
	ThreePlayers g;
	CHECK(playerStatusConnected(g.nets[0].get(), 5)); // a computer's slot
	CHECK(playerStatusConnected(g.nets[0].get(), -1));
}

TEST_CASE("players screen: the status text of a gone player and of a gone observer; a computer and a single player game never show it (RW 0x915D0B)")
{
	SkirmishGameInfo game;
	PlayerStatusInput in;
	for (int i = 0; i < 4; ++i)
	{
		game.slots[i].state = i == 3 ? SLOT_EASY_AI : SLOT_PLAYER;
		game.slots[i].name = u"P" + std::u16string(1, (char16_t)(u'0' + i));
		in.slots[i].hasPlayer = true;
		in.slots[i].connected = i == 0;
	}
	game.slots[1].origPlayerTemplate = PLAYERTEMPLATE_OBSERVER;
	in.slots[1].observer = true;
	in.slots[2].defeated = true; // gone counts before defeated
	in.game = &game;
	in.localSlot = 0;
	in.network = true;
	const Labels labels;
	const NoSetup setup;
	PlayerStatusInfo info = makePlayerStatusInfo(in, setup, &labels);
	REQUIRE(info.rows.size() == 4);
	CHECK(info.rows[0].fields[3] == "GUI:PlayerAlive");
	CHECK(info.rows[1].fields[3] == "GUI:PlayerObserverGone");
	CHECK(info.rows[2].fields[3] == "GUI:PlayerGone");
	CHECK(info.rows[3].fields[3] == "GUI:PlayerAlive");
	CHECK(info.rows[1].color == -1); // white (RW 0x783171)
	in.network = false;
	info = makePlayerStatusInfo(in, setup, &labels);
	REQUIRE(info.rows.size() == 4);
	CHECK(info.rows[1].fields[3] == "GUI:PlayerAlive");
	CHECK(info.rows[2].fields[3] == "GUI:PlayerDead");
}
