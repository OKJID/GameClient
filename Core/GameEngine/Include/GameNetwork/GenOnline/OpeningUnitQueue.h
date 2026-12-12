#pragma once

// Local intents for one load screen. This state never enters the simulation.
class OpeningUnitQueue
{
public:
	bool request(unsigned capacity)
	{
		if (m_closed || m_pending >= capacity)
			return false;
		++m_pending;
		return true;
	}

	unsigned pending() const { return m_pending; }

	unsigned consumeIfStarted(bool started)
	{
		if (!started)
			return 0;
		const unsigned orders = m_pending;
		cancel();
		return orders;
	}

	void cancel()
	{
		m_pending = 0;
		m_closed = true;
	}

private:
	unsigned m_pending = 0;
	bool m_closed = false;
};
