#include "eos_packet_handler.h"
#include <vector>

CPacketReceiver receiver;

void CPacketReceiver::Tick()
{
	if (m_Handlers.Count() == 0 || !eosnet.IsLoggedIn())
		return;

	CUtlVector<int> channels;
	FOR_EACH_VEC(m_Handlers, i)
	{
		if (!m_Handlers[i])
			continue;

		int ch = m_Handlers[i]->GetChannel();
		if (channels.Find(ch) == channels.InvalidIndex())
		{
			channels.AddToTail(ch);
		}
	}

	static constexpr int MAX_RECV_BUFFER = 16 * 1024 * 1024;
	static std::vector<char> data(MAX_RECV_BUFFER);

	FOR_EACH_VEC(channels, c)
	{
		const int ch = channels[c];

		while (true)
		{
			int size = MAX_RECV_BUFFER;
			char from[256] = {};

			EReceiveResult res = eosnet.ReceiveP2PPacket(data.data(), &size, from, sizeof(from), ch);
			if (res != EReceiveResult::Success)
				break;

			FOR_EACH_VEC(m_Handlers, i)
			{
				if (m_Handlers[i] && m_Handlers[i]->GetChannel() == ch)
				{
					m_Handlers[i]->PacketReceived(data.data(), size, from);
				}
			}
		}
	}
}

void CPacketReceiver::AddReceiveHandler(IPacketReceiveHandler* hnd)
{
	if (hnd && m_Handlers.Find(hnd) == m_Handlers.InvalidIndex())
	{
		m_Handlers.AddToTail(hnd);
	}
}

void CPacketReceiver::RemoveReceiveHandler(IPacketReceiveHandler* hnd)
{
	m_Handlers.FindAndRemove(hnd);
}
