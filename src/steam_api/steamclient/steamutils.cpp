#include "steamutils.h"
#include "networking/eos_puid_mapper.h"
#include "networking/eos_avatar.h"
#include "networking/eos_networking.h"
#include "networking/eos_packet_handler.h"

// returns true if the image exists, and valid sizes were filled out
bool CSteamUtils::GetImageSize(int iImage, uint32* pnWidth, uint32* pnHeight)
{
	int wide, tall;
	avatar.GetImageSize(iImage, wide, tall);
	*pnWidth = wide;
	*pnHeight = tall;
	return ((wide > 0) && (tall > 0));
}

// returns true if the image exists, and the buffer was successfully filled out
// results are returned in RGBA format
// the destination buffer size should be 4 * height * width * sizeof(char)
bool CSteamUtils::GetImageRGBA(int iImage, uint8* pubDest, int nDestBufferSize)
{
	avatar.GetAvatarRGBA(iImage, (char*)pubDest, nDestBufferSize);
	return true;
}

void CSteamUtils::SetAvatarFile(const char* av)
{
	avatar.SetLocalAvatarFromFile(av);
	strcpy_s(m_szAvatarFile, sizeof(m_szAvatarFile), av);
}

void CSteamUtils::GetAvatarFile(char* avatar, int maxsize)
{
	strcpy_s(avatar, maxsize, m_szAvatarFile);
}