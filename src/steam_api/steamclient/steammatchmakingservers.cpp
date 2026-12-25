#include "callback_system.h"
#include "steammatchmakingservers.h"

CSteamMatchMakingServers::CSteamMatchMakingServers(class SteamCallbacks* callbacks)
{
	this->callbacks = callbacks;

	m_eActiveType = eInvalidServer;

	for (int i = 0; i < 6; i++)
	{
		m_pRequests[i] = new ListRequest();
		m_pRequests[i]->type = eInvalidServer;
	}

	for (int i = 0; i < 6; ++i)
	{
		m_pServerList[i] = nullptr;
	}
}

CSteamMatchMakingServers::~CSteamMatchMakingServers()
{
	for (int idx = 0; idx < 6; idx++)
	{
		if (m_pServerList[idx])
		{
			delete m_pServerList[idx];
		}
	}
}

ListRequest* CSteamMatchMakingServers::CreateRequest(EServerType type)
{
	if (m_pRequests[type]->type == eInvalidServer)
		m_pRequests[type]->type = type;

	return m_pRequests[type];
}

HServerListRequest CSteamMatchMakingServers::RequestInternetServerList(AppId_t iApp, ARRAY_COUNT(nFilters) MatchMakingKeyValuePair_t** ppchFilters, uint32 nFilters, ISteamMatchmakingServerListResponse* pRequestServersResponse)
{
	m_eActiveType = eInternetServer;

	// Check to see if the list exists for this type of servers. If not, create a new instance.
	if (!m_pServerList[m_eActiveType])
	{
		m_pServerList[m_eActiveType] = new CServerList(*m_pServerList[m_eActiveType], m_eActiveType);
	}

	// Make sure to tell our list about a callback it should process
	m_pServerList[m_eActiveType]->SetListParameters(iApp, m_eActiveType, pRequestServersResponse);

	// Process filters as passed from the VGUI
	if (ppchFilters && nFilters)
		m_pServerList[m_eActiveType]->SetFilters(ppchFilters, nFilters);

	// Go go go!!!
	if (iApp != 0)
	{
		this->Refresh();
	}

	return CreateRequest(m_eActiveType);
}

HServerListRequest CSteamMatchMakingServers::RequestLANServerList(unsigned int a1, ISteamMatchmakingServerListResponse* a2)
{
	m_eActiveType = eLANServer;

	if (!m_pServerList[m_eActiveType])
	{
		m_pServerList[m_eActiveType] = new CServerList(*m_pServerList[m_eActiveType], m_eActiveType);
	}

	m_pServerList[m_eActiveType]->SetListParameters(a1, m_eActiveType, a2);

	//m_pServerList[m_eActiveType]->StartRefreshLan(a1);
	m_pServerList[m_eActiveType]->StartRefreshLan();

	return CreateRequest(m_eActiveType);
}
HServerListRequest CSteamMatchMakingServers::RequestFriendsServerList(uint32 iApp, MatchMakingKeyValuePair_t** ppchFilters, uint32 nFilters, ISteamMatchmakingServerListResponse* pRequestServersResponse)
{
	m_eActiveType = eFriendsServer;

	if (!m_pServerList[m_eActiveType])
	{
		m_pServerList[m_eActiveType] = new CServerList(*m_pServerList[m_eActiveType], m_eActiveType);
	}

	// Make sure to tell our list about a callback it should process
	m_pServerList[m_eActiveType]->SetListParameters(iApp, m_eActiveType, pRequestServersResponse);

	return CreateRequest(m_eActiveType);
}

HServerListRequest CSteamMatchMakingServers::RequestFavoritesServerList(uint32 iApp, MatchMakingKeyValuePair_t** ppchFilters, uint32 nFilters, ISteamMatchmakingServerListResponse* pRequestServersResponse)
{
	m_eActiveType = eFavoritesServer;

	if (!m_pServerList[m_eActiveType])
	{
		m_pServerList[m_eActiveType] = new CServerList(*m_pServerList[m_eActiveType], m_eActiveType);
	}

	// Make sure to tell our list about a callback it should process
	m_pServerList[m_eActiveType]->SetListParameters(iApp, m_eActiveType, pRequestServersResponse);

	// Process filters as passed from the VGUI
	if (ppchFilters && nFilters)
		m_pServerList[m_eActiveType]->SetFilters(ppchFilters, nFilters);

	// Go go go!!!
	if (iApp != 0)
		m_pServerList[m_eActiveType]->GetServers(m_eActiveType);

	return CreateRequest(m_eActiveType);
}

HServerListRequest CSteamMatchMakingServers::RequestHistoryServerList(uint32 iApp, MatchMakingKeyValuePair_t** ppchFilters, uint32 nFilters, ISteamMatchmakingServerListResponse* pRequestServersResponse)
{
	m_eActiveType = eHistoryServer;

	if (!m_pServerList[m_eActiveType])
	{
		m_pServerList[m_eActiveType] = new CServerList(*m_pServerList[m_eActiveType], m_eActiveType);
	}
	// Make sure to tell our list about a callback it should process
	m_pServerList[m_eActiveType]->SetListParameters(iApp, m_eActiveType, pRequestServersResponse);

	// Process filters as passed from the VGUI
	if (ppchFilters && nFilters)
		m_pServerList[m_eActiveType]->SetFilters(ppchFilters, nFilters);

	// Go go go!!!
	if (iApp != 0)
		m_pServerList[m_eActiveType]->GetServers(m_eActiveType);

	return CreateRequest(m_eActiveType);
}

HServerListRequest CSteamMatchMakingServers::RequestSpectatorServerList(uint32 iApp, MatchMakingKeyValuePair_t** ppchFilters, uint32 nFilters, ISteamMatchmakingServerListResponse* pRequestServersResponse)
{
	m_eActiveType = eSpectatorServer;

	if (!m_pServerList[m_eActiveType])
	{
		m_pServerList[m_eActiveType] = new CServerList(*m_pServerList[m_eActiveType], m_eActiveType);
	}

	m_pServerList[m_eActiveType]->SetListParameters(iApp, m_eActiveType, pRequestServersResponse);
	if (ppchFilters && nFilters)
		m_pServerList[m_eActiveType]->SetFilters(ppchFilters, nFilters);

	if (iApp != 0)
	{
		this->Refresh();
	}

	return CreateRequest(m_eActiveType);
}

void CSteamMatchMakingServers::ReleaseRequest(HServerListRequest hServerListRequest) {
	hServerListRequest = nullptr;
}

gameserveritem_t* CSteamMatchMakingServers::GetServerDetails(HServerListRequest hRequest, int iServer)
{
	if (!hRequest)
		return nullptr;

	auto* request = static_cast<ListRequest*>(hRequest);
	if (request->type == eInvalidServer)
		return nullptr;

	auto* list = m_pServerList[request->type];
	if (!list)
		return nullptr;

	return list->GetServer(iServer);
}

void CSteamMatchMakingServers::CancelQuery(HServerListRequest hRequest)
{
	if (!hRequest)
		return;

	ListRequest* request = (ListRequest*)hRequest;

	if (request->type == eInvalidServer || m_eActiveType == eInvalidServer) 
		return;

	this->m_pServerList[m_eActiveType]->StopRefresh();
}
void CSteamMatchMakingServers::RefreshQuery(HServerListRequest hRequest)
{
	if (!hRequest)
		return;

	ListRequest* request = (ListRequest*)hRequest;

	if (request->type == eInvalidServer || m_eActiveType == eInvalidServer) 
		return;

	this->m_pServerList[m_eActiveType]->QuickRefresh();
}
bool CSteamMatchMakingServers::IsRefreshing(HServerListRequest hRequest)
{
	if (!hRequest)
		return false;

	ListRequest* request = (ListRequest*)hRequest;

	if (request->type != eInvalidServer && m_eActiveType != eInvalidServer)
	{
		if (m_pServerList[m_eActiveType])
		{
			return this->m_pServerList[m_eActiveType]->IsRefreshing();
		}
	}
	return false;
}
int CSteamMatchMakingServers::GetServerCount(HServerListRequest hRequest)
{
	if (!hRequest)
		return 0;

	ListRequest* request = (ListRequest*)hRequest;

	m_eActiveType = request->type;
	if (!m_pServerList[m_eActiveType])
	{
		m_pServerList[m_eActiveType] = new CServerList(*m_pServerList[m_eActiveType], m_eActiveType);
	}
	return m_pServerList[m_eActiveType]->ServerCount(m_eActiveType);
}

void CSteamMatchMakingServers::RefreshServer(HServerListRequest hRequest, int a2)
{
	// voided
}

HServerQuery CSteamMatchMakingServers::PingServer(unsigned int a1, unsigned short a2, ISteamMatchmakingPingResponse* a3)
{
	if (m_eActiveType != eInvalidServer)
		return m_pServerList[m_eActiveType]->PingServer(a1, a2, a3);

	return 0;
}

HServerQuery CSteamMatchMakingServers::PlayerDetails(unsigned int a1, unsigned short a2, ISteamMatchmakingPlayersResponse* a3)
{
	if (m_eActiveType != eInvalidServer)
		return m_pServerList[m_eActiveType]->PlayerDetails(a1, a2, a3);

	return 0;
}

HServerQuery CSteamMatchMakingServers::ServerRules(unsigned int a1, unsigned short a2, ISteamMatchmakingRulesResponse* a3)
{
	//if (m_eActiveType != eInvalidServer)
	//	return m_pServerList[m_eActiveType]->ServerRules(a1, a2, a3);

	return 0;
}

void CSteamMatchMakingServers::CancelServerQuery(HServerQuery query)
{
	m_pServerList[m_eActiveType]->CancelServerQuery(query);
}

void CSteamMatchMakingServers::Refresh()
{
	if (m_eActiveType != eInvalidServer)
		m_pServerList[m_eActiveType]->StartRefresh();
}

void CSteamMatchMakingServers::RunFrame()
{
	if (m_eActiveType != eInvalidServer) 
		m_pServerList[m_eActiveType]->RunFrame();
}

void CSteamMatchMakingServers::RunCallbacks()
{
	// todo
}

EServerType CSteamMatchMakingServers::GetActiveType()
{
	return m_eActiveType;
}

HServerListRequest CSteamMatchMakingServers::GetCurrentRequest()
{
	return m_pRequests[m_eActiveType];
}

int CSteamMatchMakingServers::AddToFavorites(uint32 nAppID, uint32 nIP, uint16 nConnPort, uint32 rTime32LastPlayedOnServer)
{
	EServerType type = nAppID ? eFavoritesServer : eHistoryServer;
	if (!m_pServerList[type])
		return 0;

	m_pServerList[type]->AddToFavorites(nAppID, nIP, nConnPort, rTime32LastPlayedOnServer);
	return 1;
}

bool CSteamMatchMakingServers::RemoveFromFavorites(uint32 nAppID, uint32 nIP, uint16 nConnPort)
{
	if (!m_pServerList[eFavoritesServer])
		return false;
	
	m_pServerList[eFavoritesServer]->RemoveFromFavorites(nAppID, nIP, nConnPort);
	return true;
}

bool CSteamMatchMakingServers::GetFavoriteGame(int iGame, uint32* pnAppID, uint32* pnIP, uint16* pnConnPort, uint16* pnQueryPort, uint32* punFlags, uint32* pRTime32LastPlayedOnServer)
{
	if (!m_pServerList[eFavoritesServer])
		return false;
	return m_pServerList[eFavoritesServer]->GetFavoriteGame(iGame, pnAppID, pnIP, pnConnPort, pnQueryPort, punFlags, pRTime32LastPlayedOnServer);
}