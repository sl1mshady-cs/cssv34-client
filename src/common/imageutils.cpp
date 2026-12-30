#include "imageutils.h"
#include "filesystem.h"
#include "utlbuffer.h"
#include "bitmap/bitmap.h"
#include "bitmap/tgawriter.h"
#include "vtf/vtf.h"

#ifdef CLIENT_DLL
#include "cdll_int.h"
extern IVEngineClient* engine;
#elif ENGINE_DLL
#include "common.h"
#elif REPLAY_DLL
#include "replay/ienginereplay.h"
extern IEngineReplay* g_pEngine;
#elif !defined( UTILS )
#include "cdll_int.h"
extern IVEngineClient* engine;
#endif

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_NO_SIMD
#include "../thirdparty/stb/stb_image.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include "../thirdparty/stb/stb_image_write.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

//-----------------------------------------------------------------------------
// Вспомогательные функции ввода/вывода через g_pFullFileSystem
//-----------------------------------------------------------------------------
static void StbWriteToUtlBufferCallback(void* context, void* data, int size)
{
	CUtlBuffer* pBuf = static_cast<CUtlBuffer*>(context);
	if (pBuf && data && size > 0)
	{
		pBuf->Put(data, size);
	}
}

static bool LoadFileToBuffer(const char* pszPath, CUtlBuffer& buf)
{
	if (!pszPath || !pszPath[0] || !g_pFullFileSystem)
		return false;

	return g_pFullFileSystem->ReadFile(pszPath, NULL, buf);
}

static bool SaveBufferToFile(const char* pszPath, CUtlBuffer& buf)
{
	if (!pszPath || !pszPath[0] || !g_pFullFileSystem)
		return false;

	return g_pFullFileSystem->WriteFile(pszPath, NULL, buf);
}

static void DoCopyFile(const char* source, const char* destination)
{
	CUtlBuffer fileBuf;
	if (LoadFileToBuffer(source, fileBuf))
	{
		SaveBufferToFile(destination, fileBuf);
	}
}

//-----------------------------------------------------------------------------
// Чтение VTF в RGBA8888
//-----------------------------------------------------------------------------
unsigned char* ImgUtl_ReadVTFAsRGBA(const char* vtfPath, int& width, int& height, ConversionErrorType& errcode)
{
	CUtlBuffer bufFileContents;
	if (!LoadFileToBuffer(vtfPath, bufFileContents))
	{
		errcode = CE_CANT_OPEN_SOURCE_FILE;
		return NULL;
	}

	IVTFTexture* pVTFTexture = CreateVTFTexture();
	if (!pVTFTexture->Unserialize(bufFileContents))
	{
		DestroyVTFTexture(pVTFTexture);
		errcode = CE_ERROR_PARSING_SOURCE;
		return NULL;
	}

	width = pVTFTexture->Width();
	height = pVTFTexture->Height();
	pVTFTexture->ConvertImageFormat(IMAGE_FORMAT_RGBA8888, false);

	int nMemSize = ImageLoader::GetMemRequired(width, height, 1, IMAGE_FORMAT_RGBA8888, false);
	unsigned char* pMemImage = (unsigned char*)malloc(nMemSize);
	if (!pMemImage)
	{
		DestroyVTFTexture(pVTFTexture);
		errcode = CE_MEMORY_ERROR;
		return NULL;
	}

	Q_memcpy(pMemImage, pVTFTexture->ImageData(), nMemSize);
	DestroyVTFTexture(pVTFTexture);

	errcode = CE_SUCCESS;
	return pMemImage;
}

//-----------------------------------------------------------------------------
// Чтение любого поддерживаемого stb_image формата (PNG, JPG, BMP, TGA) в RGBA8888
//-----------------------------------------------------------------------------
static unsigned char* LoadStbRGBAFromPath(const char* path, int& width, int& height, ConversionErrorType& errcode)
{
	CUtlBuffer fileBuf;
	if (!LoadFileToBuffer(path, fileBuf))
	{
		errcode = CE_CANT_OPEN_SOURCE_FILE;
		return NULL;
	}

	int channels = 0;
	stbi_uc* stbData = stbi_load_from_memory(
		(const stbi_uc*)fileBuf.Base(),
		fileBuf.TellPut(),
		&width,
		&height,
		&channels,
		4
	);

	if (!stbData)
	{
		errcode = CE_ERROR_PARSING_SOURCE;
		return NULL;
	}

	size_t memSize = (size_t)width * (size_t)height * 4;
	unsigned char* retBuf = (unsigned char*)malloc(memSize);
	if (!retBuf)
	{
		stbi_image_free(stbData);
		errcode = CE_MEMORY_ERROR;
		return NULL;
	}

	Q_memcpy(retBuf, stbData, memSize);
	stbi_image_free(stbData);

	errcode = CE_SUCCESS;
	return retBuf;
}

unsigned char* ImgUtl_ReadTGAAsRGBA(const char* tgaPath, int& width, int& height, ConversionErrorType& errcode, TGAHeader& tgaHeader)
{
	memset(&tgaHeader, 0, sizeof(tgaHeader));
	unsigned char* buf = LoadStbRGBAFromPath(tgaPath, width, height, errcode);
	if (buf)
	{
		tgaHeader.imagetype = 2;
		tgaHeader.width = (short)width;
		tgaHeader.height = (short)height;
		tgaHeader.bits = 32;
		tgaHeader.descriptor = 0x20;
	}
	return buf;
}

unsigned char* ImgUtl_ReadJPEGAsRGBA(const char* jpegPath, int& width, int& height, ConversionErrorType& errcode)
{
	return LoadStbRGBAFromPath(jpegPath, width, height, errcode);
}

unsigned char* ImgUtl_ReadPNGAsRGBA(const char* pngPath, int& width, int& height, ConversionErrorType& errcode)
{
	return LoadStbRGBAFromPath(pngPath, width, height, errcode);
}

unsigned char* ImgUtl_ReadPNGAsRGBAFromBuffer(CUtlBuffer& buffer, int& width, int& height, ConversionErrorType& errcode)
{
	int channels = 0;
	stbi_uc* stbData = stbi_load_from_memory(
		(const stbi_uc*)buffer.Base(),
		buffer.TellPut(),
		&width,
		&height,
		&channels,
		4
	);

	if (!stbData)
	{
		errcode = CE_ERROR_PARSING_SOURCE;
		return NULL;
	}

	size_t memSize = (size_t)width * (size_t)height * 4;
	unsigned char* retBuf = (unsigned char*)malloc(memSize);
	if (!retBuf)
	{
		stbi_image_free(stbData);
		errcode = CE_MEMORY_ERROR;
		return NULL;
	}

	Q_memcpy(retBuf, stbData, memSize);
	stbi_image_free(stbData);

	errcode = CE_SUCCESS;
	return retBuf;
}

unsigned char* ImgUtl_ReadBMPAsRGBA(const char* bmpPath, int& width, int& height, ConversionErrorType& errcode)
{
	return LoadStbRGBAFromPath(bmpPath, width, height, errcode);
}

unsigned char* ImgUtl_ReadImageAsRGBA(const char* path, int& width, int& height, ConversionErrorType& errcode)
{
	const char* pExt = V_GetFileExtension(path);
	if (pExt && !Q_stricmp(pExt, "vtf"))
	{
		return ImgUtl_ReadVTFAsRGBA(path, width, height, errcode);
	}
	return LoadStbRGBAFromPath(path, width, height, errcode);
}

//-----------------------------------------------------------------------------
// Конвертация в TGA через stb_image_write и g_pFullFileSystem
//-----------------------------------------------------------------------------
ConversionErrorType ImgUtl_ConvertJPEGToTGA(const char* jpegpath, const char* tgaPath, bool bRequirePowerOfTwo)
{
	int w = 0, h = 0;
	ConversionErrorType err;
	unsigned char* rgba = LoadStbRGBAFromPath(jpegpath, w, h, err);
	if (!rgba)
		return err;

	if (bRequirePowerOfTwo && (!IsPowerOfTwo(w) || !IsPowerOfTwo(h)))
	{
		free(rgba);
		return CE_SOURCE_FILE_SIZE_NOT_SUPPORTED;
	}

	CUtlBuffer outBuf;
	int ok = stbi_write_tga_to_func(StbWriteToUtlBufferCallback, &outBuf, w, h, 4, rgba);
	free(rgba);

	if (!ok || !SaveBufferToFile(tgaPath, outBuf))
		return CE_ERROR_WRITING_OUTPUT_FILE;

	return CE_SUCCESS;
}

ConversionErrorType ImgUtl_ConvertBMPToTGA(const char* bmpPath, const char* tgaPath)
{
	return ImgUtl_ConvertJPEGToTGA(bmpPath, tgaPath, false);
}

//-----------------------------------------------------------------------------
// Масштабирование и паддинг RGBA8888
//-----------------------------------------------------------------------------
ConversionErrorType ImgUtl_StretchRGBAImage(const unsigned char* srcBuf, const int srcWidth, const int srcHeight,
	unsigned char* destBuf, const int destWidth, const int destHeight)
{
	if (!srcBuf || !destBuf || srcWidth <= 0 || srcHeight <= 0 || destWidth <= 0 || destHeight <= 0)
		return CE_CANT_OPEN_SOURCE_FILE;

	float ratioX = (float)srcWidth / (float)destWidth;
	float ratioY = (float)srcHeight / (float)destHeight;

	for (int destRow = 0; destRow < destHeight; ++destRow)
	{
		for (int destColumn = 0; destColumn < destWidth; ++destColumn)
		{
			float srcCenterX = ratioX * (destColumn + 0.5f);
			float srcCenterY = ratioY * (destRow + 0.5f);

			float srcStartX = max(0.0f, srcCenterX - ratioX * 0.5f);
			float srcStartY = max(0.0f, srcCenterY - ratioY * 0.5f);
			float srcEndX = min((float)srcWidth, srcCenterX + ratioX * 0.5f);
			float srcEndY = min((float)srcHeight, srcCenterY + ratioY * 0.5f);

			float destR = 0.0f, destG = 0.0f, destB = 0.0f, destA = 0.0f;

			float curY = srcStartY;
			while (curY < srcEndY)
			{
				float nextY = min(srcEndY, (float)((int)curY + 1));
				float hFrac = nextY - curY;

				float curX = srcStartX;
				while (curX < srcEndX)
				{
					float nextX = min(srcEndX, (float)((int)curX + 1));
					float wFrac = nextX - curX;
					float weight = (wFrac / ratioX) * (hFrac / ratioY);

					int px = min((int)curX, srcWidth - 1);
					int py = min((int)curY, srcHeight - 1);
					const unsigned char* p = srcBuf + (py * srcWidth + px) * 4;

					destR += p[0] * weight;
					destG += p[1] * weight;
					destB += p[2] * weight;
					destA += p[3] * weight;

					curX = nextX;
				}
				curY = nextY;
			}

			unsigned char* dst = destBuf + (destRow * destWidth + destColumn) * 4;
			dst[0] = (unsigned char)min((int)(destR + 0.5f), 255);
			dst[1] = (unsigned char)min((int)(destG + 0.5f), 255);
			dst[2] = (unsigned char)min((int)(destB + 0.5f), 255);
			dst[3] = (unsigned char)min((int)(destA + 0.5f), 255);
		}
	}

	return CE_SUCCESS;
}

ConversionErrorType ImgUtl_PadRGBAImage(const unsigned char* srcBuf, const int srcWidth, const int srcHeight,
	unsigned char* destBuf, const int destWidth, const int destHeight)
{
	if (!srcBuf || !destBuf)
		return CE_CANT_OPEN_SOURCE_FILE;

	memset(destBuf, 0, destWidth * destHeight * 4);

	if (destWidth < srcWidth || destHeight < srcHeight)
		return CE_ERROR_PARSING_SOURCE;

	int padX = (destWidth - srcWidth) / 2;
	int padY = (destHeight - srcHeight) / 2;

	for (int row = 0; row < srcHeight; ++row)
	{
		unsigned char* dst = destBuf + ((row + padY) * destWidth + padX) * 4;
		const unsigned char* src = srcBuf + (row * srcWidth) * 4;
		memcpy(dst, src, srcWidth * 4);
	}

	return CE_SUCCESS;
}

static int NextPowerOfTwo(int v)
{
	int p = 1;
	while (p < v)
		p <<= 1;
	return p;
}

ConversionErrorType ImgUtl_ConvertTGA(const char* tgaPath, int nMaxWidth, int nMaxHeight)
{
	int w = 0, h = 0;
	ConversionErrorType err;
	unsigned char* srcBuf = LoadStbRGBAFromPath(tgaPath, w, h, err);
	if (!srcBuf)
		return err;

	if (w <= 0 || h <= 0)
	{
		free(srcBuf);
		return CE_ERROR_PARSING_SOURCE;
	}

	int potW = NextPowerOfTwo(w);
	int potH = NextPowerOfTwo(h);
	if (nMaxWidth != -1 && potW > nMaxWidth) potW = nMaxWidth;
	if (nMaxHeight != -1 && potH > nMaxHeight) potH = nMaxHeight;

	float ratioX = (float)potW / w;
	float ratioY = (float)potH / h;
	int fitW = (ratioX < ratioY) ? potW : max(1, (int)(w * ratioY + 0.5f));
	int fitH = (ratioY < ratioX) ? potH : max(1, (int)(h * ratioX + 0.5f));

	unsigned char* stretched = (unsigned char*)malloc(fitW * fitH * 4);
	unsigned char* padded = (unsigned char*)malloc(potW * potH * 4);
	if (!stretched || !padded)
	{
		free(srcBuf);
		free(stretched);
		free(padded);
		return CE_MEMORY_ERROR;
	}

	ImgUtl_StretchRGBAImage(srcBuf, w, h, stretched, fitW, fitH);
	ImgUtl_PadRGBAImage(stretched, fitW, fitH, padded, potW, potH);

	CUtlBuffer outBuf;
	int ok = stbi_write_tga_to_func(StbWriteToUtlBufferCallback, &outBuf, potW, potH, 4, padded);

	free(srcBuf);
	free(stretched);
	free(padded);

	if (!ok || !SaveBufferToFile(tgaPath, outBuf))
		return CE_ERROR_WRITING_OUTPUT_FILE;

	return CE_SUCCESS;
}

//-----------------------------------------------------------------------------
// Прямая сборка VTF из RGBA8888 без внешнего vtex_dll
//-----------------------------------------------------------------------------
static bool WriteRGBAToVTFFile(const unsigned char* rgba, int width, int height, const char* outVtfFullPath)
{
	IVTFTexture* pVTF = CreateVTFTexture();
	if (!pVTF)
		return false;

	if (!pVTF->Init(width, height, 1, IMAGE_FORMAT_RGBA8888, TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT | TEXTUREFLAGS_NOMIP, 1))
	{
		DestroyVTFTexture(pVTF);
		return false;
	}

	unsigned char* pDst = pVTF->ImageData(0, 0, 0);
	if (!pDst)
	{
		DestroyVTFTexture(pVTF);
		return false;
	}

	memcpy(pDst, rgba, width * height * 4);

	CUtlBuffer outBuf;
	if (!pVTF->Serialize(outBuf))
	{
		DestroyVTFTexture(pVTF);
		return false;
	}

	DestroyVTFTexture(pVTF);
	return SaveBufferToFile(outVtfFullPath, outBuf);
}

ConversionErrorType ImgUtl_ConvertTGAToVTF(const char* tgaPath, int nMaxWidth, int nMaxHeight)
{
	int w = 0, h = 0;
	ConversionErrorType err;
	unsigned char* rgba = LoadStbRGBAFromPath(tgaPath, w, h, err);
	if (!rgba)
		return err;

	if (!IsPowerOfTwo(w) || !IsPowerOfTwo(h) ||
		(nMaxWidth != -1 && w > nMaxWidth) || (nMaxHeight != -1 && h > nMaxHeight))
	{
		free(rgba);
		return CE_SOURCE_FILE_SIZE_NOT_SUPPORTED;
	}

	char vtfPath[MAX_PATH * 2];
	V_StripExtension(tgaPath, vtfPath, sizeof(vtfPath));
	V_strcat_safe(vtfPath, ".vtf", sizeof(vtfPath));

	bool ok = WriteRGBAToVTFFile(rgba, w, h, vtfPath);
	free(rgba);
	return ok ? CE_SUCCESS : CE_ERROR_WRITING_OUTPUT_FILE;
}

ConversionErrorType ImgUtl_WriteGenericVMT(const char* vtfPath, const char* pMaterialsSubDir)
{
	if (!vtfPath || !pMaterialsSubDir || !g_pFullFileSystem)
		return CE_ERROR_WRITING_OUTPUT_FILE;

	char vmtPath[MAX_PATH * 4];
	V_StripExtension(vtfPath, vmtPath, sizeof(vmtPath));
	V_strcat_safe(vmtPath, ".vmt", sizeof(vmtPath));

	char filename[MAX_PATH];
	V_FileBase(vtfPath, filename, sizeof(filename));

	char szSubDir[MAX_PATH * 2];
	V_strcpy_safe(szSubDir, pMaterialsSubDir);
	if (szSubDir[0] == '\\' || szSubDir[0] == '/')
		memmove(szSubDir, szSubDir + 1, strlen(szSubDir));
	V_StripTrailingSlash(szSubDir);
	V_FixSlashes(szSubDir, '/');

	CUtlBuffer vmtBuf(0, 256, CUtlBuffer::TEXT_BUFFER);
	vmtBuf.Printf(
		"\"UnlitGeneric\"\n"
		"{\n"
		"\t\"$basetexture\"\t\"%s/%s\"\n"
		"\t\"$translucent\" \"1\"\n"
		"\t\"$ignorez\" \"1\"\n"
		"\t\"$vertexcolor\" \"1\"\n"
		"\t\"$vertexalpha\" \"1\"\n"
		"}\n",
		szSubDir, filename);

	return SaveBufferToFile(vmtPath, vmtBuf) ? CE_SUCCESS : CE_ERROR_WRITING_OUTPUT_FILE;
}

ConversionErrorType ImgUtl_ConvertToVTFAndDumpVMT(const char* pInPath, const char* pMaterialsSubDir, int nMaxWidth, int nMaxHeight)
{
	if (!pInPath || !pInPath[0] || !pMaterialsSubDir)
		return CE_ERROR_PARSING_SOURCE;

	const char* pExt = V_GetFileExtension(pInPath);
	bool bIsAlreadyVTF = (pExt && !Q_stricmp(pExt, "vtf"));

	char szOutDir[MAX_PATH * 2];
	V_strcpy_safe(szOutDir, IsPosix() ? "/materials/" : "\\materials\\");
	const char* pSub = (pMaterialsSubDir[0] == '\\' || pMaterialsSubDir[0] == '/') ? pMaterialsSubDir + 1 : pMaterialsSubDir;
	V_strcat_safe(szOutDir, pSub, sizeof(szOutDir));
	Q_StripTrailingSlash(szOutDir);
	Q_AppendSlash(szOutDir, sizeof(szOutDir));
	Q_FixSlashes(szOutDir, CORRECT_PATH_SEPARATOR);

	char baseName[MAX_PATH];
	V_FileBase(pInPath, baseName, sizeof(baseName));

	char finalPath[MAX_PATH * 2];
#ifdef ENGINE_DLL
	Q_strncpy(finalPath, com_gamedir, sizeof(finalPath));
#elif defined( REPLAY_DLL )
	Q_strncpy(finalPath, g_pEngine->GetGameDir(), sizeof(finalPath));
#elif !defined( UTILS )
	Q_strncpy(finalPath, engine->GetGameDirectory(), sizeof(finalPath));
#else
	finalPath[0] = '\0';
#endif
	V_strcat_safe(finalPath, szOutDir, sizeof(finalPath));
	V_strcat_safe(finalPath, baseName, sizeof(finalPath));
	V_strcat_safe(finalPath, ".vtf", sizeof(finalPath));

	if (g_pFullFileSystem)
	{
		g_pFullFileSystem->CreateDirHierarchy(szOutDir + 1, "GAME");
	}

	if (bIsAlreadyVTF)
	{
		if (Q_stricmp(pInPath, finalPath) != 0)
		{
			DoCopyFile(pInPath, finalPath);
		}
		return ImgUtl_WriteGenericVMT(finalPath, pMaterialsSubDir);
	}

	int w = 0, h = 0;
	ConversionErrorType err;
	unsigned char* srcBuf = LoadStbRGBAFromPath(pInPath, w, h, err);
	if (!srcBuf)
		return err;

	if (w <= 0 || h <= 0)
	{
		free(srcBuf);
		return CE_ERROR_PARSING_SOURCE;
	}

	int potW = NextPowerOfTwo(w);
	int potH = NextPowerOfTwo(h);
	if (nMaxWidth != -1 && potW > nMaxWidth) potW = nMaxWidth;
	if (nMaxHeight != -1 && potH > nMaxHeight) potH = nMaxHeight;

	float ratioX = (float)potW / w;
	float ratioY = (float)potH / h;
	int fitW = (ratioX < ratioY) ? potW : max(1, (int)(w * ratioY + 0.5f));
	int fitH = (ratioY < ratioX) ? potH : max(1, (int)(h * ratioX + 0.5f));

	unsigned char* stretched = (unsigned char*)malloc(fitW * fitH * 4);
	unsigned char* padded = (unsigned char*)malloc(potW * potH * 4);
	if (!stretched || !padded)
	{
		free(srcBuf);
		free(stretched);
		free(padded);
		return CE_MEMORY_ERROR;
	}

	ImgUtl_StretchRGBAImage(srcBuf, w, h, stretched, fitW, fitH);
	ImgUtl_PadRGBAImage(stretched, fitW, fitH, padded, potW, potH);
	free(srcBuf);
	free(stretched);

	bool bVtfOk = WriteRGBAToVTFFile(padded, potW, potH, finalPath);
	free(padded);

	if (!bVtfOk)
		return CE_ERROR_WRITING_OUTPUT_FILE;

	return ImgUtl_WriteGenericVMT(finalPath, pMaterialsSubDir);
}

//-----------------------------------------------------------------------------
// Запись PNG и JPEG через stb_image_write и g_pFullFileSystem
//-----------------------------------------------------------------------------
ConversionErrorType ImgUtl_WriteRGBAAsPNGToBuffer(const unsigned char* pRGBAData, int nWidth, int nHeight, CUtlBuffer& bufOutData, int nStride)
{
	if (!pRGBAData || nWidth <= 0 || nHeight <= 0)
		return CE_CANT_OPEN_SOURCE_FILE;

	if (nStride <= 0)
		nStride = nWidth * 4;

	int ok = stbi_write_png_to_func(StbWriteToUtlBufferCallback, &bufOutData, nWidth, nHeight, 4, pRGBAData, nStride);
	return ok ? CE_SUCCESS : CE_ERROR_WRITING_OUTPUT_FILE;
}

bool ImgUtl_WriteRGBToJPEG(unsigned char* pSrcBuf, unsigned int nSrcWidth, unsigned int nSrcHeight, const char* lpszFilename)
{
	if (!pSrcBuf || !lpszFilename)
		return false;

	CUtlBuffer outBuf;
	if (!stbi_write_jpg_to_func(StbWriteToUtlBufferCallback, &outBuf, (int)nSrcWidth, (int)nSrcHeight, 3, pSrcBuf, 95))
		return false;

	return SaveBufferToFile(lpszFilename, outBuf);
}

ConversionErrorType ImgUtl_WriteRGBAAsJPEGToBuffer(const unsigned char* pRGBAData, int nWidth, int nHeight, CUtlBuffer& bufOutData, int nStride)
{
	if (!pRGBAData || nWidth <= 0 || nHeight <= 0)
		return CE_CANT_OPEN_SOURCE_FILE;

	if (nStride <= 0)
		nStride = nWidth * 4;

	unsigned char* rgb = (unsigned char*)malloc(nWidth * nHeight * 3);
	if (!rgb)
		return CE_MEMORY_ERROR;

	for (int y = 0; y < nHeight; ++y)
	{
		const unsigned char* srcRow = pRGBAData + y * nStride;
		unsigned char* dstRow = rgb + y * nWidth * 3;
		for (int x = 0; x < nWidth; ++x)
		{
			dstRow[x * 3 + 0] = srcRow[x * 4 + 0];
			dstRow[x * 3 + 1] = srcRow[x * 4 + 1];
			dstRow[x * 3 + 2] = srcRow[x * 4 + 2];
		}
	}

	int ok = stbi_write_jpg_to_func(StbWriteToUtlBufferCallback, &bufOutData, nWidth, nHeight, 3, rgb, 95);
	free(rgb);
	return ok ? CE_SUCCESS : CE_ERROR_WRITING_OUTPUT_FILE;
}

//-----------------------------------------------------------------------------
// Работа с Bitmap_t
//-----------------------------------------------------------------------------
ConversionErrorType ImgUtl_LoadBitmap(const char* pszFilename, Bitmap_t& bitmap)
{
	bitmap.Clear();
	ConversionErrorType nErrorCode;
	int width = 0, height = 0;
	unsigned char* buffer = ImgUtl_ReadImageAsRGBA(pszFilename, width, height, nErrorCode);
	if (nErrorCode != CE_SUCCESS)
		return nErrorCode;

	bitmap.SetBuffer(width, height, IMAGE_FORMAT_RGBA8888, buffer, true, width * 4);
	return CE_SUCCESS;
}

static ConversionErrorType ImgUtl_LoadJPEGBitmapFromBuffer(CUtlBuffer& fileData, Bitmap_t& bitmap)
{
	return ImgUtl_LoadPNGBitmapFromBuffer(fileData, bitmap);
}

static ConversionErrorType ImgUtl_SaveJPEGBitmapToBuffer(CUtlBuffer& fileData, const Bitmap_t& bitmap)
{
	if (!bitmap.IsValid())
		return CE_CANT_OPEN_SOURCE_FILE;

	if (bitmap.Format() != IMAGE_FORMAT_RGBA8888)
		return CE_SOURCE_FILE_FORMAT_NOT_SUPPORTED;

	return ImgUtl_WriteRGBAAsJPEGToBuffer(bitmap.GetBits(), bitmap.Width(), bitmap.Height(), fileData, bitmap.Stride());
}

ConversionErrorType ImgUtl_LoadBitmapFromBuffer(CUtlBuffer& fileData, Bitmap_t& bitmap, ImageFileFormat eImageFileFormat)
{
	switch (eImageFileFormat)
	{
	case kImageFileFormat_PNG:
		return ImgUtl_LoadPNGBitmapFromBuffer(fileData, bitmap);
	case kImageFileFormat_JPG:
		return ImgUtl_LoadJPEGBitmapFromBuffer(fileData, bitmap);
	}
	return CE_SOURCE_FILE_FORMAT_NOT_SUPPORTED;
}

ConversionErrorType ImgUtl_SaveBitmapToBuffer(CUtlBuffer& fileData, const Bitmap_t& bitmap, ImageFileFormat eImageFileFormat)
{
	switch (eImageFileFormat)
	{
	case kImageFileFormat_PNG:
		return ImgUtl_SavePNGBitmapToBuffer(fileData, bitmap);
	case kImageFileFormat_JPG:
		return ImgUtl_SaveJPEGBitmapToBuffer(fileData, bitmap);
	}
	return CE_SOURCE_FILE_FORMAT_NOT_SUPPORTED;
}

ConversionErrorType ImgUtl_LoadPNGBitmapFromBuffer(CUtlBuffer& fileData, Bitmap_t& bitmap)
{
	bitmap.Clear();
	ConversionErrorType nErrorCode;
	int width = 0, height = 0;
	unsigned char* buffer = ImgUtl_ReadPNGAsRGBAFromBuffer(fileData, width, height, nErrorCode);
	if (nErrorCode != CE_SUCCESS)
		return nErrorCode;

	bitmap.SetBuffer(width, height, IMAGE_FORMAT_RGBA8888, buffer, true, width * 4);
	return CE_SUCCESS;
}

ConversionErrorType ImgUtl_SavePNGBitmapToBuffer(CUtlBuffer& fileData, const Bitmap_t& bitmap)
{
	if (!bitmap.IsValid())
		return CE_CANT_OPEN_SOURCE_FILE;

	if (bitmap.Format() != IMAGE_FORMAT_RGBA8888)
		return CE_SOURCE_FILE_FORMAT_NOT_SUPPORTED;

	return ImgUtl_WriteRGBAAsPNGToBuffer(bitmap.GetBits(), bitmap.Width(), bitmap.Height(), fileData, bitmap.Stride());
}

ConversionErrorType ImgUtl_ResizeBitmap(Bitmap_t& destBitmap, int nWidth, int nHeight, const Bitmap_t* pImgSource)
{
	Bitmap_t temp;
	if (!pImgSource || pImgSource == &destBitmap)
	{
		temp.MakeLogicalCopyOf(destBitmap, destBitmap.GetOwnsBuffer());
		pImgSource = &temp;
	}

	if (!pImgSource->IsValid())
		return CE_CANT_OPEN_SOURCE_FILE;

	if (pImgSource->Format() != IMAGE_FORMAT_RGBA8888 || pImgSource->Stride() != pImgSource->Width() * 4)
		return CE_SOURCE_FILE_FORMAT_NOT_SUPPORTED;

	destBitmap.Init(nWidth, nHeight, IMAGE_FORMAT_RGBA8888);
	if (!destBitmap.IsValid())
		return CE_MEMORY_ERROR;

	return ImgUtl_StretchRGBAImage(
		pImgSource->GetBits(), pImgSource->Width(), pImgSource->Height(),
		destBitmap.GetBits(), destBitmap.Width(), destBitmap.Height()
	);
}
