#include "eos_avatar.h"
#include "eos_puid_mapper.h"
#include <tier0/platform.h>
#include <tier0/dbg.h>
#include <tier1/checksum_crc.h>
#include <tier1/convar.h>
#include <filesystem.h>
#include <cstring>
#include <cmath>
#include <algorithm>
#include "../../callback_system.h"
#include "../../steamclient.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_TGA
#define STBI_ONLY_BMP
#include "stb/stb_image.h"

CEOSAvatarImage avatar;

ConVar rev_avatar_debug("rev_avatar_debug", "0", FCVAR_ARCHIVE, "Enable debug logging for EOS P2P avatars");

#define AVATAR_LOG(...) \
	do { \
		if (rev_avatar_debug.GetBool()) { \
			Msg("[EOSAvatar] " __VA_ARGS__); \
		} \
	} while (0)

static constexpr double AVATAR_REQUEST_COOLDOWN = 5.0;
static constexpr double AVATAR_REFRESH_INTERVAL = 15.0;

static const char* SendResultToString(ESendResult res)
{
	switch (res)
	{
	case Sent:               return "Sent";
	case SendNotInitialized: return "SendNotInitialized";
	case SendNotLoggedIn:    return "SendNotLoggedIn";
	case SendOffline:        return "SendOffline";
	case TooLarge:           return "TooLarge";
	default:                 return "Unknown";
	}
}

static EAvatarSize ChooseBestRequestSize()
{
	constexpr int headerSize = offsetof(Packet_AvatarImageResponse, data);
	constexpr int bytes184 = 184 * 184 * 4;
	if (headerSize + bytes184 <= AVATAR_MAXSIZE)
		return EAvatarSize::AvatarSize184x184;

	return EAvatarSize::AvatarSize64x64;
}

int CEOSAvatarImage::GetDimensionForSize(EAvatarSize size)
{
	switch (size)
	{
	case EAvatarSize::AvatarSize32x32:   return 32;
	case EAvatarSize::AvatarSize64x64:   return 64;
	case EAvatarSize::AvatarSize184x184: return 184;
	default: return 0;
	}
}

void CEOSAvatarImage::Initialize()
{
	m_Avatars.clear();
	m_UserMap.clear();

	m_Avatars.emplace_back();
	memset(m_LocalAvatars, 0, sizeof(m_LocalAvatars));
	m_LocalAvatarHash = 0;

	receiver.AddReceiveHandler(this);
	AVATAR_LOG("Initialized on P2P channel %d (AVATAR_MAXSIZE=%d)\n", AVATAR_P2P_CHANNEL, AVATAR_MAXSIZE);
}

void CEOSAvatarImage::Shutdown()
{
	AVATAR_LOG("Shutdown (cached users: %zu, entries: %zu)\n", m_UserMap.size(), m_Avatars.size());
	receiver.RemoveReceiveHandler(this);
	m_Avatars.clear();
	m_UserMap.clear();
	memset(m_LocalAvatars, 0, sizeof(m_LocalAvatars));
	m_LocalAvatarHash = 0;
}

bool CEOSAvatarImage::IsAvatarAvailable(const char* puid, EAvatarSize size) const
{
	if (!puid || !puid[0])
		return false;

	int idx = (int)size;
	if (idx < 0 || idx >= (int)EAvatarSize::AvatarSizeCount)
		return false;

	auto it = m_UserMap.find(puid);
	if (it == m_UserMap.end())
		return false;

	int handle = it->second.handles[idx];
	return handle > 0 && handle < (int)m_Avatars.size() && !m_Avatars[handle].rgba.empty();
}

int CEOSAvatarImage::StoreAvatarData(EAvatarSize size, const uint8* rgbaData, int dataBytes)
{
	int dim = GetDimensionForSize(size);
	int expectedBytes = dim * dim * 4;
	if (dim <= 0 || !rgbaData || dataBytes < expectedBytes)
	{
		AVATAR_LOG("StoreAvatarData failed: dim=%d, data=%p, bytes=%d (expected %d)\n",
			dim, rgbaData, dataBytes, expectedBytes);
		return 0;
	}

	AvatarEntry entry;
	entry.width = dim;
	entry.height = dim;
	entry.rgba.assign(rgbaData, rgbaData + expectedBytes);

	m_Avatars.push_back(std::move(entry));
	int newHandle = (int)m_Avatars.size() - 1;
	AVATAR_LOG("Stored avatar %dx%d -> handle=%d\n", dim, dim, newHandle);
	return newHandle;
}

void CEOSAvatarImage::NotifyAvatarChanged(const char* puid)
{
	if (!puid || !puid[0] || !g_pSteamClient || !g_pSteamClient->callbacks_client)
	{
		AVATAR_LOG("NotifyAvatarChanged skipped: invalid puid or g_pSteamClient\n");
		return;
	}

	uint64 steamId64 = g_PUIDMapper.GetSteamID(puid);
	if (steamId64 == 0)
	{
		AVATAR_LOG("NotifyAvatarChanged: PUID '%s' has no mapped SteamID64 yet\n", puid);
		return;
	}

	PersonaStateChange_t ch;
	ch.m_ulSteamID = steamId64;
	ch.m_nChangeFlags = k_EPersonaChangeAvatar;

	g_pSteamClient->callbacks_client->AddCallbackResult(
		PersonaStateChange_t::k_iCallback, &ch, sizeof(ch));

	AVATAR_LOG("Fired PersonaStateChange_t (k_EPersonaChangeAvatar) for PUID='%s' (SteamID=%llu)\n",
		puid, (unsigned long long)steamId64);
}

bool CEOSAvatarImage::Request(const char* puid)
{
	if (!puid || !puid[0])
		return false;

	if (strcmp(eosnet.GetLocalPUID().c_str(), puid) == 0)
		return false;

	UserAvatars& userEntry = m_UserMap[puid];
	double now = Plat_FloatTime();

	EAvatarSize reqSize = ChooseBestRequestSize();
	bool missing = !IsAvatarAvailable(puid, reqSize);

	if (missing && (now - userEntry.lastRequestTime[0] >= AVATAR_REQUEST_COOLDOWN))
	{
		userEntry.lastRequestTime[0] = now;

		Packet_AvatarImageRequest req;
		req.type = PACKET_AVATARIMAGEREQUEST_ID;
		req.size = reqSize;
		req.knownHash = userEntry.cachedHash;

		ESendResult res = eosnet.SendP2PPacket(puid, (const char*)&req, sizeof(req), AVATAR_P2P_CHANNEL, true);
		AVATAR_LOG("Request() -> PUID='%s', size=%dx%d, knownHash=0x%08X, result=%s\n",
			puid, GetDimensionForSize(reqSize), GetDimensionForSize(reqSize),
			req.knownHash, SendResultToString(res));
	}

	if (!missing && userEntry.nextRefreshTime == 0.0)
	{
		userEntry.nextRefreshTime = now + AVATAR_REFRESH_INTERVAL;
	}

	return missing;
}

void CEOSAvatarImage::Tick()
{
	if (!eosnet.IsLoggedIn() || m_UserMap.empty())
		return;

	const double now = Plat_FloatTime();
	const EAvatarSize reqSize = ChooseBestRequestSize();

	for (auto& kv : m_UserMap)
	{
		const std::string& puid = kv.first;
		UserAvatars& userEntry = kv.second;

		bool loaded = IsAvatarAvailable(puid.c_str(), reqSize);

		if (!loaded)
		{
			if (now - userEntry.lastRequestTime[0] >= AVATAR_REQUEST_COOLDOWN)
			{
				userEntry.lastRequestTime[0] = now;

				Packet_AvatarImageRequest req;
				req.type = PACKET_AVATARIMAGEREQUEST_ID;
				req.size = reqSize;
				req.knownHash = userEntry.cachedHash;

				ESendResult res = eosnet.SendP2PPacket(puid.c_str(), (const char*)&req, sizeof(req), AVATAR_P2P_CHANNEL, true);
				AVATAR_LOG("Tick() retry missing -> PUID='%s', size=%dx%d, knownHash=0x%08X, result=%s\n",
					puid.c_str(), GetDimensionForSize(reqSize), GetDimensionForSize(reqSize),
					req.knownHash, SendResultToString(res));
			}
		}
		else if (now >= userEntry.nextRefreshTime)
		{
			userEntry.nextRefreshTime = now + AVATAR_REFRESH_INTERVAL;
			userEntry.lastRequestTime[0] = now;

			Packet_AvatarImageRequest req;
			req.type = PACKET_AVATARIMAGEREQUEST_ID;
			req.size = reqSize;
			req.knownHash = userEntry.cachedHash;

			ESendResult res = eosnet.SendP2PPacket(puid.c_str(), (const char*)&req, sizeof(req), AVATAR_P2P_CHANNEL, true);
			AVATAR_LOG("Tick() periodic refresh -> PUID='%s', size=%dx%d, knownHash=0x%08X, result=%s\n",
				puid.c_str(), GetDimensionForSize(reqSize), GetDimensionForSize(reqSize),
				req.knownHash, SendResultToString(res));
		}
	}
}

int CEOSAvatarImage::GetAvatar(EAvatarSize size, const char* puid)
{
	if (!puid || !puid[0])
		return 0;

	int idx = (int)size;
	if (idx < 0 || idx >= (int)EAvatarSize::AvatarSizeCount)
		return 0;

	if (strcmp(eosnet.GetLocalPUID().c_str(), puid) == 0)
	{
		return m_LocalAvatars[idx];
	}

	auto it = m_UserMap.find(puid);
	if (it == m_UserMap.end())
		return 0;

	return it->second.handles[idx];
}

static void BilinearResizePass(const uint8* src, int srcW, int srcH, uint8* dst, int dstW, int dstH)
{
	for (int y = 0; y < dstH; ++y)
	{
		float gy = ((float)y + 0.5f) * ((float)srcH / (float)dstH) - 0.5f;
		int y0 = MAX(0, MIN((int)floorf(gy), srcH - 1));
		int y1 = MAX(0, MIN(y0 + 1, srcH - 1));
		float fy = gy - floorf(gy);

		for (int x = 0; x < dstW; ++x)
		{
			float gx = ((float)x + 0.5f) * ((float)srcW / (float)dstW) - 0.5f;
			int x0 = MAX(0, MIN((int)floorf(gx), srcW - 1));
			int x1 = MAX(0, MIN(x0 + 1, srcW - 1));
			float fx = gx - floorf(gx);

			const uint8* p00 = src + (y0 * srcW + x0) * 4;
			const uint8* p10 = src + (y0 * srcW + x1) * 4;
			const uint8* p01 = src + (y1 * srcW + x0) * 4;
			const uint8* p11 = src + (y1 * srcW + x1) * 4;

			uint8* out = dst + (y * dstW + x) * 4;
			for (int c = 0; c < 4; ++c)
			{
				float top = p00[c] * (1.0f - fx) + p10[c] * fx;
				float bot = p01[c] * (1.0f - fx) + p11[c] * fx;
				out[c] = (uint8)(top * (1.0f - fy) + bot * fy + 0.5f);
			}
		}
	}
}

void CEOSAvatarImage::ResizeRGBA(const uint8* src, int srcW, int srcH, uint8* dst, int dstW, int dstH)
{
	if (!src || !dst || srcW <= 0 || srcH <= 0 || dstW <= 0 || dstH <= 0)
		return;

	if (srcW == dstW && srcH == dstH)
	{
		memcpy(dst, src, dstW * dstH * 4);
		return;
	}

	// Ступенчатое уменьшение 2x для устранения алиасинга при сжатии больших изображений
	std::vector<uint8> stepBufA;
	std::vector<uint8> stepBufB;
	const uint8* curPtr = src;
	int curW = srcW;
	int curH = srcH;
	bool useA = true;

	while (curW > dstW * 2 || curH > dstH * 2)
	{
		int nextW = MAX(dstW, curW / 2);
		int nextH = MAX(dstH, curH / 2);

		std::vector<uint8>& nextBuf = useA ? stepBufA : stepBufB;
		nextBuf.resize(nextW * nextH * 4);
		BilinearResizePass(curPtr, curW, curH, nextBuf.data(), nextW, nextH);

		curPtr = nextBuf.data();
		curW = nextW;
		curH = nextH;
		useA = !useA;
	}

	BilinearResizePass(curPtr, curW, curH, dst, dstW, dstH);
}

int CEOSAvatarImage::SetLocalAvatarFromFile(const char* file)
{
	if (!file || !file[0])
	{
		AVATAR_LOG("SetLocalAvatarFromFile: empty path\n");
		return 0;
	}

	int width = 0, height = 0, channels = 0;
	uint8* pixels = stbi_load(file, &width, &height, &channels, 4);
	if (!pixels || width <= 0 || height <= 0)
	{
		AVATAR_LOG("SetLocalAvatarFromFile: stbi_load failed for '%s' (reason: %s)\n",
			file, stbi_failure_reason() ? stbi_failure_reason() : "unknown");
		if (pixels)
			stbi_image_free(pixels);
		return 0;
	}

	CRC32_t crc;
	CRC32_Init(&crc);
	CRC32_ProcessBuffer(&crc, pixels, width * height * 4);
	CRC32_Final(&crc);
	m_LocalAvatarHash = (crc != 0) ? (uint32)crc : 1;

	AVATAR_LOG("SetLocalAvatarFromFile: loaded '%s' (%dx%d, channels=%d), hash=0x%08X\n",
		file, width, height, channels, m_LocalAvatarHash);

	const EAvatarSize sizes[] = {
		EAvatarSize::AvatarSize184x184,
		EAvatarSize::AvatarSize64x64,
		EAvatarSize::AvatarSize32x32
	};

	std::vector<uint8> resizedBuf;
	for (EAvatarSize sz : sizes)
	{
		int targetDim = GetDimensionForSize(sz);
		int targetBytes = targetDim * targetDim * 4;
		resizedBuf.resize(targetBytes);

		if (width == targetDim && height == targetDim)
		{
			memcpy(resizedBuf.data(), pixels, targetBytes);
		}
		else
		{
			ResizeRGBA(pixels, width, height, resizedBuf.data(), targetDim, targetDim);
		}

		int existing = m_LocalAvatars[(int)sz];
		if (existing > 0 && existing < (int)m_Avatars.size())
		{
			m_Avatars[existing].width = targetDim;
			m_Avatars[existing].height = targetDim;
			m_Avatars[existing].rgba = resizedBuf;
			AVATAR_LOG("Updated local avatar %dx%d -> handle=%d\n", targetDim, targetDim, existing);
		}
		else
		{
			m_LocalAvatars[(int)sz] = StoreAvatarData(sz, resizedBuf.data(), targetBytes);
		}
	}

	stbi_image_free(pixels);

	std::string localPuid = eosnet.GetLocalPUID();
	if (!localPuid.empty())
	{
		NotifyAvatarChanged(localPuid.c_str());
	}

	return m_LocalAvatars[(int)EAvatarSize::AvatarSize184x184];
}

void CEOSAvatarImage::GetImageSize(int iAvatar, int& wide, int& tall)
{
	if (iAvatar <= 0 || iAvatar >= (int)m_Avatars.size())
	{
		wide = 0;
		tall = 0;
		return;
	}

	wide = m_Avatars[iAvatar].width;
	tall = m_Avatars[iAvatar].height;
}

void CEOSAvatarImage::GetAvatarRGBA(int iAvatar, char* dest, int destbuffersize)
{
	if (!dest || destbuffersize <= 0)
		return;

	if (iAvatar <= 0 || iAvatar >= (int)m_Avatars.size())
	{
		memset(dest, 0, destbuffersize);
		return;
	}

	const auto& rgba = m_Avatars[iAvatar].rgba;
	int copyBytes = MIN((int)rgba.size(), destbuffersize);
	if (copyBytes > 0)
	{
		memcpy(dest, rgba.data(), copyBytes);
	}
	if (copyBytes < destbuffersize)
	{
		memset(dest + copyBytes, 0, destbuffersize - copyBytes);
	}
}

void CEOSAvatarImage::PacketReceived(const char* data, int size, const char* puid)
{
	if (!data || size < (int)sizeof(uint32) || !puid || !puid[0])
		return;

	uint32 packetType = *(const uint32*)data;

	if (packetType == PACKET_AVATARIMAGEUNCHANGED_ID)
	{
		if (size < (int)sizeof(Packet_AvatarImageUnchanged))
		{
			AVATAR_LOG("PacketReceived UNCHANGED: invalid size=%d from '%s'\n", size, puid);
			return;
		}

		const Packet_AvatarImageUnchanged* unch = (const Packet_AvatarImageUnchanged*)data;
		UserAvatars& userEntry = m_UserMap[puid];
		userEntry.cachedHash = unch->avatarHash;
		userEntry.nextRefreshTime = Plat_FloatTime() + AVATAR_REFRESH_INTERVAL;

		AVATAR_LOG("PacketReceived UNCHANGED from '%s': hash=0x%08X (next refresh in %.1fs)\n",
			puid, unch->avatarHash, AVATAR_REFRESH_INTERVAL);
	}
	else if (packetType == PACKET_AVATARIMAGERESPONSE_ID)
	{
		constexpr int headerSize = offsetof(Packet_AvatarImageResponse, data);
		if (size < headerSize)
		{
			AVATAR_LOG("PacketReceived RESPONSE: packet too small (%d < %d) from '%s'\n", size, headerSize, puid);
			return;
		}

		const Packet_AvatarImageResponse* resp = (const Packet_AvatarImageResponse*)data;
		int srcDim = GetDimensionForSize(resp->size);
		int sizeBytes = srcDim * srcDim * 4;
		if (srcDim <= 0 || size < headerSize + sizeBytes)
		{
			AVATAR_LOG("PacketReceived RESPONSE: invalid payload from '%s' (srcDim=%d, size=%d, expected=%d)\n",
				puid, srcDim, size, headerSize + sizeBytes);
			return;
		}

		AVATAR_LOG("PacketReceived RESPONSE from '%s': size=%dx%d, packetBytes=%d, hash=0x%08X\n",
			puid, srcDim, srcDim, size, resp->avatarHash);

		UserAvatars& userEntry = m_UserMap[puid];
		if (resp->avatarHash != 0)
		{
			userEntry.cachedHash = resp->avatarHash;
		}

		const EAvatarSize sizes[] = {
			EAvatarSize::AvatarSize184x184,
			EAvatarSize::AvatarSize64x64,
			EAvatarSize::AvatarSize32x32
		};

		std::vector<uint8> resizedBuf;
		bool anyStored = false;

		for (EAvatarSize sz : sizes)
		{
			int targetDim = GetDimensionForSize(sz);
			int targetBytes = targetDim * targetDim * 4;
			int existing = userEntry.handles[(int)sz];
			int handle = 0;

			const uint8* srcPtr = resp->data;
			if (targetDim != srcDim)
			{
				resizedBuf.resize(targetBytes);
				ResizeRGBA(resp->data, srcDim, srcDim, resizedBuf.data(), targetDim, targetDim);
				srcPtr = resizedBuf.data();
			}

			if (existing > 0 && existing < (int)m_Avatars.size())
			{
				m_Avatars[existing].width = targetDim;
				m_Avatars[existing].height = targetDim;
				m_Avatars[existing].rgba.assign(srcPtr, srcPtr + targetBytes);
				handle = existing;
			}
			else
			{
				handle = StoreAvatarData(sz, srcPtr, targetBytes);
			}

			if (handle > 0)
			{
				userEntry.handles[(int)sz] = handle;
				anyStored = true;
			}
		}

		if (anyStored)
		{
			userEntry.nextRefreshTime = Plat_FloatTime() + AVATAR_REFRESH_INTERVAL;
			NotifyAvatarChanged(puid);
		}
	}
	else if (packetType == PACKET_AVATARIMAGEREQUEST_ID)
	{
		if (size < (int)sizeof(Packet_AvatarImageRequest))
		{
			AVATAR_LOG("PacketReceived REQUEST: invalid size=%d from '%s'\n", size, puid);
			return;
		}

		const Packet_AvatarImageRequest* req = (const Packet_AvatarImageRequest*)data;
		int idx = (int)req->size;
		if (idx < 0 || idx >= (int)EAvatarSize::AvatarSizeCount)
		{
			AVATAR_LOG("PacketReceived REQUEST: invalid size enum=%d from '%s'\n", idx, puid);
			return;
		}

		EAvatarSize sendSize = req->size;
		int localHandle = m_LocalAvatars[idx];
		if (localHandle <= 0 || localHandle >= (int)m_Avatars.size())
		{
			AVATAR_LOG("PacketReceived REQUEST from '%s' (size=%d): local avatar not loaded yet (handle=%d)\n",
				puid, GetDimensionForSize(sendSize), localHandle);
			return;
		}

		if (m_LocalAvatarHash != 0 && req->knownHash == m_LocalAvatarHash)
		{
			Packet_AvatarImageUnchanged unch;
			unch.type = PACKET_AVATARIMAGEUNCHANGED_ID;
			unch.size = sendSize;
			unch.avatarHash = m_LocalAvatarHash;

			ESendResult res = eosnet.SendP2PPacket(puid, (const char*)&unch, sizeof(unch), AVATAR_P2P_CHANNEL, true);
			AVATAR_LOG("PacketReceived REQUEST from '%s': hash matches (0x%08X) -> sent UNCHANGED (%s)\n",
				puid, m_LocalAvatarHash, SendResultToString(res));
			return;
		}

		constexpr int headerSize = offsetof(Packet_AvatarImageResponse, data);
		if (headerSize + (int)m_Avatars[localHandle].rgba.size() > AVATAR_MAXSIZE && sendSize == EAvatarSize::AvatarSize184x184)
		{
			sendSize = EAvatarSize::AvatarSize64x64;
			localHandle = m_LocalAvatars[(int)sendSize];
			if (localHandle <= 0 || localHandle >= (int)m_Avatars.size())
				return;
		}

		const auto& localRgba = m_Avatars[localHandle].rgba;
		const int actualPacketSize = headerSize + (int)localRgba.size();
		if (localRgba.empty() || actualPacketSize > AVATAR_MAXSIZE)
		{
			AVATAR_LOG("PacketReceived REQUEST from '%s': invalid packet size=%d (max=%d)\n",
				puid, actualPacketSize, AVATAR_MAXSIZE);
			return;
		}

		std::vector<uint8> packetBuf(actualPacketSize);
		auto* resp = reinterpret_cast<Packet_AvatarImageResponse*>(packetBuf.data());
		resp->type = PACKET_AVATARIMAGERESPONSE_ID;
		resp->size = sendSize;
		resp->avatarHash = m_LocalAvatarHash;
		memcpy(resp->data, localRgba.data(), localRgba.size());

		ESendResult res = eosnet.SendP2PPacket(puid, (const char*)packetBuf.data(), actualPacketSize, AVATAR_P2P_CHANNEL, true);
		AVATAR_LOG("PacketReceived REQUEST from '%s' (knownHash=0x%08X != 0x%08X): sent RESPONSE %dx%d (%d bytes) -> %s\n",
			puid, req->knownHash, m_LocalAvatarHash,
			GetDimensionForSize(sendSize), GetDimensionForSize(sendSize),
			actualPacketSize, SendResultToString(res));
	}
	else
	{
		AVATAR_LOG("PacketReceived: unknown packetType=%u (size=%d) from '%s'\n", packetType, size, puid);
	}
}
