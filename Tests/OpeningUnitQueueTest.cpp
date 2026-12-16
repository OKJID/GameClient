#include "GameNetwork/GenOnline/OpeningUnitQueue.h"
#include <cstdlib>

namespace
{
void check(bool condition)
{
	if (!condition)
		std::abort();
}
}

int main()
{
	check(OpeningUnitQueue::isHotKeyRelease(true, false, L'q', L'Q'));
	check(OpeningUnitQueue::isHotKeyRelease(true, false, L'Q', L'q'));
	check(!OpeningUnitQueue::isHotKeyRelease(false, false, L'q', L'q'));
	check(!OpeningUnitQueue::isHotKeyRelease(true, true, L'q', L'q'));
	check(!OpeningUnitQueue::isHotKeyRelease(true, false, L'w', L'q'));
	check(!OpeningUnitQueue::isHotKeyRelease(true, false, 0, 0));
	OpeningUnitQueue fast;
	OpeningUnitQueue slow;
	constexpr unsigned fastCapacity = 3;
	constexpr unsigned slowCapacity = 2;
	unsigned fastOrders = 0;
	unsigned slowOrders = 0;
	check(fast.request(fastCapacity));
	check(fast.request(fastCapacity));
	check(fast.request(fastCapacity));
	check(!fast.request(fastCapacity));
	for (int tick = 0; tick < 10; ++tick)
	{
		if (tick == 6)
		{
			check(slow.request(slowCapacity));
			check(slow.request(slowCapacity));
			check(!slow.request(slowCapacity));
		}
		const bool secondBarrierComplete = tick >= 8;
		fastOrders += fast.consumeIfStarted(secondBarrierComplete);
		slowOrders += slow.consumeIfStarted(secondBarrierComplete);
		check(fastOrders == (secondBarrierComplete ? fastCapacity : 0));
		check(slowOrders == (secondBarrierComplete ? slowCapacity : 0));
	}
	check(!fast.request(fastCapacity));
	check(fast.consumeIfStarted(true) == 0);

	OpeningUnitQueue canceled;
	check(canceled.request(4));
	check(canceled.request(4));
	check(canceled.consumeIfStarted(false) == 0);
	canceled.cancel();
	check(!canceled.request(4));
	check(canceled.consumeIfStarted(true) == 0);

	OpeningUnitQueue full;
	check(!full.request(0));
	check(full.consumeIfStarted(true) == 0);
}
