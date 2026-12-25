#include "steamutils.h"

#ifdef REVEMU_ENABLE_EOS
#include "networking/eos_puid_mapper.h"
#include "networking/eos_avatar.h"
#include "networking/eos_networking.h"
#include "networking/eos_packet_handler.h"
#endif

// returns true if the image exists, and valid sizes were filled out
bool CSteamUtils::GetImageSize(int iImage, uint32* pnWidth, uint32* pnHeight)
{
#ifdef REVEMU_ENABLE_EOS
	int wide, tall;
	avatar.GetImageSize(iImage, wide, tall);
	*pnWidth = wide;
	*pnHeight = tall;
	return ((wide > 0) && (tall > 0));
#else
	return false;
#endif
}

// returns true if the image exists, and the buffer was successfully filled out
// results are returned in RGBA format
// the destination buffer size should be 4 * height * width * sizeof(char)
bool CSteamUtils::GetImageRGBA(int iImage, uint8* pubDest, int nDestBufferSize)
{
#ifdef REVEMU_ENABLE_EOS
	avatar.GetAvatarRGBA(iImage, (char*)pubDest, nDestBufferSize);
	return true;
#else
	return false;
#endif
}

void CSteamUtils::SetAvatarFile(const char* av)
{
#ifdef REVEMU_ENABLE_EOS
	avatar.SetLocalAvatarFromFile(av);
	V_strncpy(m_szAvatarFile, av, sizeof(m_szAvatarFile));
#endif
}

void CSteamUtils::GetAvatarFile(char* avatar, int maxsize)
{
#ifdef REVEMU_ENABLE_EOS
	V_strncpy(avatar, m_szAvatarFile, maxsize);
#endif
}