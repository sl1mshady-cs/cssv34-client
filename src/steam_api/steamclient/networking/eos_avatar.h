#pragma once
#include "eos_networking.h"
#include "eos_packet_handler.h"
#include <tier0/platform.h>
#include <vector>
#include <string>
#include <unordered_map>

#define PACKET_AVATARIMAGEREQUEST_ID   100
#define PACKET_AVATARIMAGERESPONSE_ID  101
#define PACKET_AVATARIMAGEUNCHANGED_ID 102
#define AVATAR_MAXSIZE (184 * 184 * 4 + 64)

#define AVATAR_P2P_CHANNEL 7

enum class EAvatarSize : uint32
{
	AvatarSize32x32 = 0,
	AvatarSize64x64,
	AvatarSize184x184,
	AvatarSizeCount
};

#pragma pack(push, 1)
struct Packet_AvatarImageRequest
{
	uint32 type = PACKET_AVATARIMAGEREQUEST_ID;
	EAvatarSize size;
	uint32 knownHash = 0;
};

struct Packet_AvatarImageResponse
{
	uint32 type = PACKET_AVATARIMAGERESPONSE_ID;
	EAvatarSize size;
	uint32 avatarHash = 0;
	uint8 data[AVATAR_MAXSIZE]; // RGBA8888
};

struct Packet_AvatarImageUnchanged
{
	uint32 type = PACKET_AVATARIMAGEUNCHANGED_ID;
	EAvatarSize size;
	uint32 avatarHash = 0;
};
#pragma pack(pop)

class CEOSAvatarImage : public IPacketReceiveHandler
{
public:
	void Initialize();
	void Shutdown();

	// request avatar from another user
	// return true if still requesting
	// return false if requested successfully
	bool Request(const char* puid);

	void Tick();

	// return avatar handle (0 if not available)
	int GetAvatar(EAvatarSize size, const char* puid);

	// set local player avatar, returns avatar handle (184x184)
	int SetLocalAvatarFromFile(const char* file);

	void GetImageSize(int iAvatar, int& wide, int& tall);

	void GetAvatarRGBA(int iAvatar, char* dest, int destbuffersize);

	void PacketReceived(const char* data, int size, const char* puid) override;
	int GetChannel() override { return AVATAR_P2P_CHANNEL; }

private:
	struct AvatarEntry
	{
		int width = 0;
		int height = 0;
		std::vector<uint8> rgba;
	};

	struct UserAvatars
	{
		int handles[(int)EAvatarSize::AvatarSizeCount] = { 0, 0, 0 };
		double lastRequestTime[(int)EAvatarSize::AvatarSizeCount] = { 0.0, 0.0, 0.0 };
		uint32 cachedHash = 0;
		double nextRefreshTime = 0.0;
	};

	bool IsAvatarAvailable(const char* puid, EAvatarSize size) const;
	int StoreAvatarData(EAvatarSize size, const uint8* rgbaData, int dataBytes);
	void ResizeRGBA(const uint8* src, int srcW, int srcH, uint8* dst, int dstW, int dstH);
	void NotifyAvatarChanged(const char* puid);
	static int GetDimensionForSize(EAvatarSize size);

	std::vector<AvatarEntry> m_Avatars;
	std::unordered_map<std::string, UserAvatars> m_UserMap;
	int m_LocalAvatars[(int)EAvatarSize::AvatarSizeCount] = { 0, 0, 0 };
	uint32 m_LocalAvatarHash = 0;
};

extern CEOSAvatarImage avatar;
