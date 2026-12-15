#pragma once

// Local intents for one load screen. This state never enters the simulation.
class OpeningUnitQueue
{
public:
	// TRUE for a key that runs the command of the given hotkey: the command bar acts on the release of the key without
	// a modifier, and the hotkey letter matches either case.
	static bool isHotKeyRelease(bool released, bool modifiers, wchar_t printable, wchar_t hotKey)
	{
		const auto lower = [](wchar_t c) { return (c >= L'A' && c <= L'Z') ? wchar_t(c - L'A' + L'a') : c; };
		return released && !modifiers && hotKey != 0 && lower(printable) == lower(hotKey);
	}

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
