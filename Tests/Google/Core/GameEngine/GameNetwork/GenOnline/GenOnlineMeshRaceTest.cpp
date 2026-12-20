#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/MeshReconnectPolicy.h"

#include <string>
#include <vector>

using namespace MeshReconnectPolicy;
using GenOnlineRealtime::ConnectionStep;
using GenOnlineRealtime::StartSignallingEvent;

static CandidateView Pending(LinkKind kind)
{
	CandidateView view;
	view.present = true;
	view.kind = kind;
	return view;
}

static CandidateView Connected(LinkKind kind, bool direct, int64_t connectedMs, int rttMs = -1)
{
	CandidateView view = Pending(kind);
	view.connected = true;
	view.direct = direct;
	view.connectedMs = connectedMs;
	view.medianRttMs = rttMs;
	return view;
}

static CandidateView Failed(LinkKind kind)
{
	CandidateView view = Pending(kind);
	view.failed = true;
	return view;
}

TEST(GenOnlineMeshRace, DirectLinkWinsAtOnceWhenTheOtherFailed)
{
	EXPECT_EQ(PickWinner(Connected(LinkKind::Gns, true, 1000), Failed(LinkKind::Plugin), 1000), RacePick::First);
	EXPECT_EQ(PickWinner(Failed(LinkKind::Gns), Connected(LinkKind::Plugin, true, 1000), 1000), RacePick::Second);
	EXPECT_EQ(PickWinner(Connected(LinkKind::Gns, true, 1000), CandidateView(), 1000), RacePick::First);
}

TEST(GenOnlineMeshRace, DirectLinkGivesTheOtherTheDirectWindow)
{
	const CandidateView gns = Connected(LinkKind::Gns, true, 1000);
	EXPECT_EQ(PickWinner(gns, Pending(LinkKind::Plugin), 2499), RacePick::Pending);
	EXPECT_EQ(PickWinner(gns, Pending(LinkKind::Plugin), 2500), RacePick::First);
	EXPECT_EQ(PickWinner(gns, Connected(LinkKind::Plugin, false, 1200), 2500), RacePick::First);
}

TEST(GenOnlineMeshRace, BothDirectKeepTheLowerMedianRoundTrip)
{
	const CandidateView gns = Connected(LinkKind::Gns, true, 1000, 80);
	const CandidateView eos = Connected(LinkKind::Plugin, true, 1400, 40);
	EXPECT_EQ(PickWinner(gns, eos, 2499), RacePick::Pending);
	EXPECT_EQ(PickWinner(gns, eos, 2500), RacePick::Second);
	EXPECT_EQ(PickWinner(Connected(LinkKind::Gns, true, 1000, 30), eos, 2500), RacePick::First);
}

TEST(GenOnlineMeshRace, EqualOrUnknownRoundTripsKeepTheEarlierLink)
{
	EXPECT_EQ(PickWinner(Connected(LinkKind::Gns, true, 1200, 50), Connected(LinkKind::Plugin, true, 1000, 50), 3000), RacePick::Second);
	EXPECT_EQ(PickWinner(Connected(LinkKind::Gns, true, 1000), Connected(LinkKind::Plugin, true, 1100), 3000), RacePick::First);
	EXPECT_EQ(PickWinner(Connected(LinkKind::Gns, true, 1000), Connected(LinkKind::Plugin, true, 1100, 90), 3000), RacePick::Second);
}

TEST(GenOnlineMeshRace, PluginRelayWaitsUntilGnsDirectFails)
{
	const CandidateView eosRelay = Connected(LinkKind::Plugin, false, 1000);
	EXPECT_EQ(PickWinner(Pending(LinkKind::Gns), eosRelay, 60000), RacePick::Pending);
	EXPECT_EQ(PickWinner(Failed(LinkKind::Gns), eosRelay, 1000), RacePick::Second);
}

TEST(GenOnlineMeshRace, PluginRelayBeatsARelayedGnsLink)
{
	EXPECT_EQ(PickWinner(Connected(LinkKind::Gns, false, 1000), Connected(LinkKind::Plugin, false, 2000), 2000), RacePick::Second);
	EXPECT_EQ(PickWinner(Connected(LinkKind::Plugin, false, 1000), Connected(LinkKind::Gns, false, 900), 2000), RacePick::First);
}

TEST(GenOnlineMeshRace, EveryCandidateFailed)
{
	EXPECT_EQ(PickWinner(Failed(LinkKind::Gns), Failed(LinkKind::Plugin), 1000), RacePick::AllFailed);
	EXPECT_EQ(PickWinner(Failed(LinkKind::Gns), CandidateView(), 1000), RacePick::AllFailed);
	EXPECT_EQ(PickWinner(Pending(LinkKind::Gns), Failed(LinkKind::Plugin), 1000), RacePick::Pending);
}

TEST(GenOnlineMeshRace, ReplacementKeepsTheOldLinkThatDeliversFirst)
{
	EXPECT_EQ(PickReplacement(true, true, Connected(LinkKind::Plugin, true, 1000)), ReplacePick::Old);
	EXPECT_EQ(PickReplacement(true, true, Pending(LinkKind::Plugin)), ReplacePick::Old);
}

TEST(GenOnlineMeshRace, ReplacementTakesTheCandidateThatConnects)
{
	EXPECT_EQ(PickReplacement(false, true, Connected(LinkKind::Plugin, false, 1000)), ReplacePick::New);
	EXPECT_EQ(PickReplacement(false, false, Connected(LinkKind::Gns, true, 1000)), ReplacePick::New);
	EXPECT_EQ(PickReplacement(true, false, Connected(LinkKind::Gns, true, 1000)), ReplacePick::New);
}

TEST(GenOnlineMeshRace, ReplacementNeverDropsTheOldLinkForAPendingCandidate)
{
	EXPECT_EQ(PickReplacement(false, true, Pending(LinkKind::Plugin)), ReplacePick::Pending);
	EXPECT_EQ(PickReplacement(false, false, Pending(LinkKind::Plugin)), ReplacePick::Pending);
	EXPECT_EQ(PickReplacement(false, true, Failed(LinkKind::Plugin)), ReplacePick::Abandon);
	EXPECT_EQ(PickReplacement(false, false, Failed(LinkKind::Plugin)), ReplacePick::AllFailed);
}

TEST(GenOnlineMeshRace, LowerUserDecidesHigherUserAsks)
{
	EXPECT_TRUE(DecidesLink(3, 9));
	EXPECT_FALSE(DecidesLink(9, 3));
	EXPECT_TRUE(AsksForRepair(9, 3));
	EXPECT_FALSE(AsksForRepair(3, 9));
}

TEST(GenOnlineMeshRace, AgreementDecidesOncePerAttempt)
{
	LinkAgreement agreement;
	EXPECT_FALSE(agreement.Decide(LinkKind::Gns));
	agreement.Begin(4);
	EXPECT_TRUE(agreement.Decide(LinkKind::Plugin));
	EXPECT_FALSE(agreement.Decide(LinkKind::Gns));
	EXPECT_EQ(agreement.Selected(), std::optional<LinkKind>(LinkKind::Plugin));
	agreement.Begin(5);
	EXPECT_FALSE(agreement.Selected().has_value());
}

TEST(GenOnlineMeshRace, AgreementIgnoresStaleSelects)
{
	LinkAgreement agreement;
	agreement.Begin(4);
	EXPECT_FALSE(agreement.Receive(3, LinkKind::Plugin));
	EXPECT_FALSE(agreement.Selected().has_value());
	EXPECT_TRUE(agreement.Receive(4, LinkKind::Gns));
	EXPECT_FALSE(agreement.Receive(4, LinkKind::Plugin));
	EXPECT_EQ(agreement.Selected(), std::optional<LinkKind>(LinkKind::Gns));
}

TEST(GenOnlineMeshRace, AgreementKeepsASelectThatArrivesBeforeItsAttempt)
{
	LinkAgreement agreement;
	agreement.Begin(4);
	EXPECT_FALSE(agreement.Receive(5, LinkKind::Plugin));
	EXPECT_FALSE(agreement.Selected().has_value());
	agreement.Begin(5);
	EXPECT_EQ(agreement.Selected(), std::optional<LinkKind>(LinkKind::Plugin));
	agreement.Begin(6);
	EXPECT_FALSE(agreement.Selected().has_value());
}

TEST(GenOnlineMeshRace, LoserClosesOnceItsReliableSendsDrained)
{
	LoserDrain drain;
	EXPECT_FALSE(drain.IsActive());
	EXPECT_FALSE(drain.TakeDue(5000, 0));
	drain.Begin(1000);
	EXPECT_TRUE(drain.IsActive());
	EXPECT_FALSE(drain.TakeDue(2999, 0));
	EXPECT_FALSE(drain.TakeDue(3000, 120));
	EXPECT_TRUE(drain.TakeDue(3000, 0));
	EXPECT_FALSE(drain.IsActive());
	EXPECT_FALSE(drain.TakeDue(4000, 0));
}

TEST(GenOnlineMeshRace, LoserWithPendingSendsClosesAtTheCap)
{
	LoserDrain drain;
	drain.Begin(1000);
	EXPECT_FALSE(drain.TakeDue(10999, 64));
	EXPECT_TRUE(drain.TakeDue(11000, 64));
}

TEST(GenOnlineMeshRace, LoserWithoutAPendingCountStaysOpenForTheCap)
{
	LoserDrain drain;
	drain.Begin(1000);
	EXPECT_FALSE(drain.TakeDue(3000, -1));
	EXPECT_FALSE(drain.TakeDue(10999, -1));
	EXPECT_TRUE(drain.TakeDue(11000, -1));
}

static std::vector<uint8_t> Payload(uint8_t value)
{
	return std::vector<uint8_t>(3, value);
}

TEST(GenOnlineMeshRace, SentAnticheatKeepsWhatTheSilentLinkMayHaveLost)
{
	SentAnticheatLog log;
	log.Record(Payload(1), 1000, 0);
	log.Record(Payload(2), 3900, 3500);
	log.Record(Payload(3), 6000, 5000);
	log.Record(Payload(4), 7000, 5000);

	const std::vector<std::vector<uint8_t>> undelivered = log.TakeUndelivered(5000, 30);
	ASSERT_EQ(undelivered.size(), 2u);
	EXPECT_EQ(undelivered[0], Payload(3));
	EXPECT_EQ(undelivered[1], Payload(4));
	EXPECT_TRUE(log.TakeUndelivered(5000, 30).empty());
}

TEST(GenOnlineMeshRace, SentAnticheatOfADrainedLinkWasDelivered)
{
	SentAnticheatLog log;
	log.Record(Payload(1), 6000, 5000);
	EXPECT_TRUE(log.TakeUndelivered(5000, 0).empty());
}

TEST(GenOnlineMeshRace, SentAnticheatWithoutAPendingCountCountsAsLost)
{
	SentAnticheatLog log;
	log.Record(Payload(1), 6000, 5000);
	EXPECT_EQ(log.TakeUndelivered(5000, -1).size(), 1u);
}

TEST(GenOnlineMeshRace, SentAnticheatKeepsTheNewestMessages)
{
	SentAnticheatLog log;
	for (int i = 0; i < static_cast<int>(SentAnticheatLog::MaxMessages) + 2; ++i)
	{
		log.Record(Payload(static_cast<uint8_t>(i)), 1000 + i, 0);
	}
	const std::vector<std::vector<uint8_t>> undelivered = log.TakeUndelivered(0, -1);
	ASSERT_EQ(undelivered.size(), SentAnticheatLog::MaxMessages);
	EXPECT_EQ(undelivered.front(), Payload(2));
}

TEST(GenOnlineMeshRace, FollowerTakesTheSelectedLinkOnceItCanSend)
{
	FollowerWait wait;
	const CandidateView gns = Connected(LinkKind::Gns, true, 1000);
	const CandidateView eos = Pending(LinkKind::Plugin);
	EXPECT_FALSE(wait.Winner(std::nullopt, gns, eos, 1000).has_value());
	EXPECT_FALSE(wait.Winner(LinkKind::Plugin, gns, eos, 1100).has_value());
	EXPECT_EQ(wait.Winner(LinkKind::Plugin, gns, Connected(LinkKind::Plugin, false, 1200), 1200), std::optional<LinkKind>(LinkKind::Plugin));
	EXPECT_EQ(wait.Winner(LinkKind::Gns, gns, eos, 1300), std::optional<LinkKind>(LinkKind::Gns));
}

TEST(GenOnlineMeshRace, FollowerFallsBackToTheLinkThatCanSend)
{
	FollowerWait wait;
	const CandidateView gns = Connected(LinkKind::Gns, true, 1000);
	const CandidateView eos = Pending(LinkKind::Plugin);
	EXPECT_FALSE(wait.Winner(LinkKind::Plugin, gns, eos, 1000).has_value());
	EXPECT_FALSE(wait.Winner(LinkKind::Plugin, gns, eos, 5999).has_value());
	EXPECT_EQ(wait.Winner(LinkKind::Plugin, gns, eos, 6000), std::optional<LinkKind>(LinkKind::Gns));
	EXPECT_EQ(wait.Winner(LinkKind::Plugin, eos, Connected(LinkKind::Gns, true, 1000), 6000), std::optional<LinkKind>(LinkKind::Gns));
	EXPECT_FALSE(wait.Winner(LinkKind::Plugin, eos, Pending(LinkKind::Gns), 6000).has_value());
}

TEST(GenOnlineMeshRace, PeerTransportReportFollowsTheContract)
{
	GenOnlineRealtime::ReportPeerTransportRequest request;
	request.target_user_id = 42;
	request.transport = "eos";
	EXPECT_STREQ(GenOnlineRealtime::ReportPeerTransportRequest::METHOD, "ReportPeerTransport");
	EXPECT_EQ(nlohmann::json(request).dump(), "{\"target_user_id\":42,\"transport\":\"eos\"}");
}

TEST(GenOnlineMeshRace, SilenceAsksOnceAfterThreeSeconds)
{
	MatchSilenceTrigger trigger;
	EXPECT_FALSE(trigger.Take(2999, true, true, true));
	EXPECT_TRUE(trigger.Take(3000, true, true, true));
	EXPECT_FALSE(trigger.Take(13000, true, true, true));
	EXPECT_FALSE(trigger.Take(60000, true, true, true));
}

TEST(GenOnlineMeshRace, PacketEndsTheOutage)
{
	MatchSilenceTrigger trigger;
	EXPECT_TRUE(trigger.Take(3000, true, true, true));
	EXPECT_FALSE(trigger.Take(10, true, true, true));
	EXPECT_TRUE(trigger.Take(3100, true, true, true));
}

TEST(GenOnlineMeshRace, SilenceNeedsAStartedMatchGamePacketsAndTheHigherUser)
{
	MatchSilenceTrigger trigger;
	EXPECT_FALSE(trigger.Take(5000, false, true, true));
	EXPECT_FALSE(trigger.Take(5000, true, false, true));
	EXPECT_FALSE(trigger.Take(5000, true, true, false));
	EXPECT_TRUE(trigger.Take(5000, true, true, true));
}

static StartSignallingEvent RaceEvent()
{
	StartSignallingEvent event;
	event.attempt = 1;
	event.transport = GenOnlineRealtime::GNS_TRANSPORT;
	event.relay = false;
	event.timeout_s = 8;
	return event;
}

TEST(GenOnlineMeshRace, StepWithoutCandidatesHasItsOwnLink)
{
	const ConnectionStep step = ConnectionStepOf(RaceEvent());
	ASSERT_EQ(step.candidates.size(), 1u);
	EXPECT_EQ(step.candidates[0].transport, GenOnlineRealtime::GNS_TRANSPORT);
	EXPECT_FALSE(step.candidates[0].relay);
}

TEST(GenOnlineMeshRace, StepReadsTheCandidates)
{
	const StartSignallingEvent event = nlohmann::json::parse(
		R"({"lobby_id":1,"user_id":2,"preferred_port":0,"middleware_id":"m","attempt":1,"transport":"gns","relay":false,"timeout_s":8,)"
		R"("candidates":[{"transport":"gns","relay":false},{"transport":"eos","relay":false}]})").get<StartSignallingEvent>();
	const ConnectionStep step = ConnectionStepOf(event);
	ASSERT_TRUE(step.IsValid());
	ASSERT_EQ(step.candidates.size(), 2u);
	EXPECT_EQ(step.candidates[1].transport, "eos");
	EXPECT_EQ(step.transport, GenOnlineRealtime::GNS_TRANSPORT);
}

TEST(GenOnlineMeshRace, StepWithABadCandidateIsMalformed)
{
	StartSignallingEvent event = RaceEvent();
	GenOnlineRealtime::SignallingCandidate bad;
	bad.transport = "EOS!";
	event.candidates = std::vector<GenOnlineRealtime::SignallingCandidate>(1, bad);
	EXPECT_FALSE(ConnectionStepOf(event).IsValid());
}

static ConnectionStep RaceStep(const char* first, const char* second)
{
	StartSignallingEvent event = RaceEvent();
	event.transport = first;
	GenOnlineRealtime::SignallingCandidate a;
	a.transport = first;
	GenOnlineRealtime::SignallingCandidate b;
	b.transport = second;
	event.candidates = std::vector<GenOnlineRealtime::SignallingCandidate>{ a, b };
	return ConnectionStepOf(event);
}

TEST(GenOnlineMeshRace, CandidateStepsKeepTheOrderOfTheService)
{
	const std::vector<ConnectionStep> steps = CandidateSteps(RaceStep("eos", "gns"), "eos", std::nullopt);
	ASSERT_EQ(steps.size(), 2u);
	EXPECT_EQ(steps[0].transport, "eos");
	EXPECT_EQ(steps[1].transport, GenOnlineRealtime::GNS_TRANSPORT);
	EXPECT_EQ(steps[1].attempt, 1);
	EXPECT_EQ(steps[1].timeoutS, 8);
	EXPECT_TRUE(steps[0].IsPlugin());
}

TEST(GenOnlineMeshRace, CandidateStepsSkipAPluginThisClientLacks)
{
	const std::vector<ConnectionStep> steps = CandidateSteps(RaceStep("gns", "eos"), "", std::nullopt);
	ASSERT_EQ(steps.size(), 1u);
	EXPECT_EQ(steps[0].transport, GenOnlineRealtime::GNS_TRANSPORT);
}

TEST(GenOnlineMeshRace, CandidateStepsFallBackToTheFirstLink)
{
	StartSignallingEvent event = RaceEvent();
	event.transport = "eos";
	const std::vector<ConnectionStep> steps = CandidateSteps(ConnectionStepOf(event), "", std::nullopt);
	ASSERT_EQ(steps.size(), 1u);
	EXPECT_EQ(steps[0].transport, "eos");
}

TEST(GenOnlineMeshRace, RepairSkipsTheKindOfTheWorkingLink)
{
	const std::vector<ConnectionStep> steps = CandidateSteps(RaceStep("gns", "eos"), "eos", LinkKind::Gns);
	ASSERT_EQ(steps.size(), 1u);
	EXPECT_EQ(steps[0].transport, "eos");
	EXPECT_TRUE(CandidateSteps(RaceStep("gns", "eos"), "", LinkKind::Gns).empty());
}

// Two sides of one pair run the race in one process: the decider picks and sends SELECT, the other side follows it.
struct RaceSide
{
	int64_t localUserID;
	int64_t remoteUserID;
	LinkAgreement agreement;
	std::optional<LinkKind> sending;
};

TEST(GenOnlineMeshRace, TwoSidesAgreeOnTheLinkOfTheDecider)
{
	RaceSide low{ 3, 9 };
	RaceSide high{ 9, 3 };
	low.agreement.Begin(2);
	high.agreement.Begin(2);

	// Each side sees its own round trips, only the decider's view counts.
	const CandidateView lowGns = Connected(LinkKind::Gns, true, 1000, 70);
	const CandidateView lowEos = Connected(LinkKind::Plugin, true, 1300, 45);
	const CandidateView highGns = Connected(LinkKind::Gns, true, 1010, 40);
	const CandidateView highEos = Connected(LinkKind::Plugin, true, 1290, 60);

	for (int64_t nowMs = 1000; nowMs <= 3000; nowMs += 100)
	{
		for (RaceSide* side : { &low, &high })
		{
			if (!DecidesLink(side->localUserID, side->remoteUserID))
			{
				continue;
			}
			const RacePick pick = side == &low ? PickWinner(lowGns, lowEos, nowMs) : PickWinner(highGns, highEos, nowMs);
			if (pick == RacePick::First || pick == RacePick::Second)
			{
				const LinkKind kind = pick == RacePick::First ? LinkKind::Gns : LinkKind::Plugin;
				if (side->agreement.Decide(kind))
				{
					side->sending = kind;
					RaceSide& other = side == &low ? high : low;
					EXPECT_TRUE(other.agreement.Receive(other.agreement.Attempt(), kind));
					other.sending = other.agreement.Selected();
				}
			}
		}
	}

	EXPECT_EQ(low.sending, std::optional<LinkKind>(LinkKind::Plugin));
	EXPECT_EQ(high.sending, std::optional<LinkKind>(LinkKind::Plugin));
}
