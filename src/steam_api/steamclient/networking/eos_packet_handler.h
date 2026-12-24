#pragma once
#include "eos_networking.h"
#include <tier1/utlvector.h>

class IPacketReceiveHandler
{
public:
	virtual void PacketReceived(const char* data, int size, const char* puid) = 0;
	virtual int GetChannel() = 0;
};

class CPacketReceiver
{
public:
	void Tick();

	void AddReceiveHandler(IPacketReceiveHandler* hnd);

	void RemoveReceiveHandler(IPacketReceiveHandler* hnd);
private:
	CUtlVector<IPacketReceiveHandler*> m_Handlers;
};

extern CPacketReceiver receiver;