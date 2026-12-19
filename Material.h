#pragma once
#include "RenderWare.h"
#include "CRenderWare.h"
#include <Windows.h>
#include <vector>
#include <d3d9.h>
#include "Rage.Math.h"
#include "Hash.h"

#define rwID_GTAV_DECAL_PLUGIN 0x00475435
#define EXTRA_LAYERS_COUNT 3

enum eGtaVMaterialType : uint32_t {
	GTAV_MAT_DEFAULT = 0,
	GTAV_MAT_DECAL_ALPHA = 1,
	GTAV_MAT_DECAL_DIRT = 2,
	GTAV_MAT_TERRAIN_4LYR = 3,
	GTAV_MAT_CUTOUT = 4,
	GTAV_MAT_NORMAL_SPEC = 5,
	GTAV_MAT_NORMAL_DECAL = 6,
	GTAV_MAT_CABLE = 7,
	GTAV_MAT_TREES = 8
};

enum eGtaVMaterialFlags : uint32_t {
	GTAV_FLAG_HAS_NORMAL = (1 << 0),
	GTAV_FLAG_HAS_SPECULAR = (1 << 1),
	GTAV_FLAG_HAS_TINT = (1 << 2),
	GTAV_FLAG_HARD_ALPHA = (1 << 3),
	GTAV_FLAG_HAS_PALETTE = (1 << 4),
	GTAV_FLAG_HAS_DETAIL = (1 << 5),
	GTAV_FLAG_HAS_LOOKUP = (1 << 6)
};

#pragma pack(push, 1)
struct GtaVShaderParams {
	float specIntensity;    // c0.x: SpecularIntensityMult
	float specFalloff;      // c0.y: SpecularFalloffMult
	float specFresnel;      // c0.z: SpecularFresnel
	float bumpiness;        // c0.w: Bumpiness

	float dirtMask[3];      // c1.xyz: dirtDecalMask
	float hardAlphaBlend;   // c1.w: HardAlphaBlend

	float specMask[3];      // c2.xyz: specMapIntMask
	float tintSelector;     // c2.w: TintPaletteSelector.x (выбор строки палитры)
};

struct GtaVChunkHeader {
	uint32_t decalType;
	uint32_t flags;
	GtaVShaderParams params;
};

struct GtaVFullChunk {
	GtaVChunkHeader hdr;
	char extraTexNames[EXTRA_LAYERS_COUNT][32];
	char normalTexName[32];
	char specTexName[32];
	char extraNormalNames[EXTRA_LAYERS_COUNT][32];
	char paletteTexName[32];
	char lookupTexName[32];
};
#pragma pack(pop)

unsigned int GetAlignedSize(char* str)
{
	return (strlen(str) + 4) & ~3;
}

class CTexture
{
public:
	struct {
		unsigned char filtering;
		unsigned char uAddressing : 4;
		unsigned char vAddressing : 4;
		unsigned char generateMipMaps : 1;
		unsigned char padding;
		char nameAligned[32];
	} _StreamData;
	unsigned int nameLength;

	void Set(const char* name)
	{
		char buf[512] = { 0 };
		if (name && *name) {
			strcpy_s(buf, sizeof(buf), name);
			if (strlen(buf) > 31) {
				sprintf_s(buf, sizeof(buf), "%X", GetHashKey(buf, 0));
			}
		}
		strncpy_s(_StreamData.nameAligned, sizeof(_StreamData.nameAligned), buf, 31);
		_StreamData.nameAligned[31] = '\0';
		nameLength = GetAlignedSize(_StreamData.nameAligned);
		_StreamData.filtering = rwFILTERLINEARMIPLINEAR;
		_StreamData.uAddressing = rwTEXTUREADDRESSCLAMP;
		_StreamData.vAddressing = rwTEXTUREADDRESSCLAMP;
		_StreamData.generateMipMaps = 0;
	}

	bool Write(RwStream* stream)
	{
		unsigned int null = 0;
		if (!gtaRwStreamWriteVersionedChunkHeader(stream, rwID_TEXTURE, nameLength + 4 + 28 + 12 + 12, 0x36003, 0xFFFF))
			return false;
		if (!gtaRwStreamWriteVersionedChunkHeader(stream, rwID_STRUCT, 4, 0x36003, 0xFFFF))
			return false;
		if (!gtaRwStreamWrite(stream, &_StreamData, 4))
			return false;
		if (!gtaRwStreamWriteVersionedChunkHeader(stream, rwID_STRING, nameLength, 0x36003, 0xFFFF))
			return false;
		if (!gtaRwStreamWrite(stream, _StreamData.nameAligned, nameLength))
			return false;
		if (!gtaRwStreamWriteVersionedChunkHeader(stream, rwID_STRING, 4, 0x36003, 0xFFFF))
			return false;
		if (!gtaRwStreamWrite(stream, &null, 4))
			return false;
		if (!gtaRwStreamWriteVersionedChunkHeader(stream, rwID_EXTENSION, 0, 0x36003, 0xFFFF))
			return false;
		return true;
	}

	unsigned int GetStreamSize()
	{
		return nameLength + 28 + 4 + 12 + 12;
	}
};

class CMaterial
{
public:
	enum { SHADER_NAME_LEN = 100 };

	struct {
		unsigned int flags;
		RwRGBA color;
		unsigned int unused;
		unsigned int textured;
		RwSurfaceProperties surfaceProps;
	} _StreamData;

	char shaderName[SHADER_NAME_LEN];
	unsigned int shaderHash;

	unsigned int decalType;
	GtaVFullChunk chunkData;

	unsigned int matID;
	unsigned int numTris;

	CTexture texture;

	void InitChunkDefaults()
	{
		memset(&chunkData, 0, sizeof(GtaVFullChunk));
		chunkData.hdr.decalType = GTAV_MAT_DEFAULT;
		chunkData.hdr.flags = 0;

		chunkData.hdr.params.specIntensity = 0.0f;
		chunkData.hdr.params.specFalloff = 100.0f;
		chunkData.hdr.params.specFresnel = 0.97f;
		chunkData.hdr.params.bumpiness = 1.0f;

		chunkData.hdr.params.dirtMask[0] = 1.0f;
		chunkData.hdr.params.dirtMask[1] = 0.0f;
		chunkData.hdr.params.dirtMask[2] = 0.0f;
		chunkData.hdr.params.hardAlphaBlend = 1.0f;

		chunkData.hdr.params.specMask[0] = 1.0f;
		chunkData.hdr.params.specMask[1] = 1.0f;
		chunkData.hdr.params.specMask[2] = 1.0f;
		chunkData.hdr.params.tintSelector = 0.0f;
	}

	static void FormatTexName32(char dst[32], const char* rawName)
	{
		if (!rawName || !*rawName) return;
		char buf[512];
		strcpy_s(buf, sizeof(buf), rawName);
		if (strlen(buf) > 31) {
			sprintf_s(buf, sizeof(buf), "%X", GetHashKey(buf, 0));
		}
		strncpy(dst, buf, 31);
		dst[31] = '\0';
	}

	void SetExtraTexture(int slot, const char* rawName)
	{
		if (slot < 0 || slot >= EXTRA_LAYERS_COUNT) return;
		FormatTexName32(chunkData.extraTexNames[slot], rawName);
	}

	void SetExtraNormalTexture(int slot, const char* rawName)
	{
		if (slot < 0 || slot >= EXTRA_LAYERS_COUNT) return;
		FormatTexName32(chunkData.extraNormalNames[slot], rawName);
		chunkData.hdr.flags |= GTAV_FLAG_HAS_NORMAL;
	}

	void SetNormalTexture(const char* rawName)
	{
		if (!rawName || !*rawName) return;
		FormatTexName32(chunkData.normalTexName, rawName);
		chunkData.hdr.flags |= GTAV_FLAG_HAS_NORMAL;
	}

	void SetSpecularTexture(const char* rawName)
	{
		if (!rawName || !*rawName) return;
		FormatTexName32(chunkData.specTexName, rawName);
		chunkData.hdr.flags |= GTAV_FLAG_HAS_SPECULAR;
	}

	void SetPaletteTexture(const char* rawName)
	{
		if (!rawName || !*rawName) return;
		FormatTexName32(chunkData.paletteTexName, rawName);
		chunkData.hdr.flags |= GTAV_FLAG_HAS_PALETTE;
	}

	void SetLookupTexture(const char* rawName)
	{
		if (!rawName || !*rawName) return;
		FormatTexName32(chunkData.lookupTexName, rawName);
		chunkData.hdr.flags |= GTAV_FLAG_HAS_LOOKUP;
	}

	void Set(char* name, RwRGBA& color, unsigned int hash, unsigned int id = 0, bool resetChunk = true, unsigned int spsHash = 0, unsigned char renderBucket = 0)
	{
		shaderHash = hash;
		if (resetChunk) {
			InitChunkDefaults();
			decalType = GTAV_MAT_DEFAULT;
		}
		if (spsHash != 0) {
			if (spsHash == GetHashKey("cutout.sps", 0) ||
				spsHash == GetHashKey("normal_cutout.sps", 0) ||
				spsHash == GetHashKey("cutout_tnt.sps", 0) ||
				spsHash == GetHashKey("normal_cutout_tnt.sps", 0))
			{
				decalType = GTAV_MAT_CUTOUT;
			}
			else if (spsHash == GetHashKey("normal_spec_decal.sps", 0) ||
				spsHash == GetHashKey("normal_decal.sps", 0) ||
				spsHash == GetHashKey("normal_decal_tnt.sps", 0) ||
				spsHash == GetHashKey("normal_spec_decal_tnt.sps", 0))
			{
				decalType = GTAV_MAT_NORMAL_DECAL;
			}
			else if (spsHash == GetHashKey("cable.sps", 0) ||
				spsHash == GetHashKey("cable_tnt.sps", 0))
			{
				decalType = GTAV_MAT_CABLE;
			}
			else if (spsHash == GetHashKey("terrain_cb_w_4lyr.sps", 0) ||
				spsHash == GetHashKey("terrain_cb_w_4lyr_tnt.sps", 0) ||
				spsHash == GetHashKey("terrain_cb_w_4lyr_cm.sps", 0) ||
				spsHash == GetHashKey("terrain_cb_w_4lyr_cm_tnt.sps", 0) ||
				spsHash == GetHashKey("terrain_cb_4lyr.sps", 0) ||
				spsHash == GetHashKey("terrain_cb_4lyr_cm.sps", 0) ||
				spsHash == GetHashKey("terrain_cb_4lyr_cm_tnt.sps", 0) ||
				spsHash == GetHashKey("terrain_cb_w_4lyr_2tex.sps", 0) ||
				spsHash == GetHashKey("terrain_cb_w_4lyr_2tex_pxm.sps", 0) ||
				spsHash == GetHashKey("terrain_cb_w_4lyr_2tex_blend.sps", 0) ||
				spsHash == GetHashKey("terrain_cb_w_4lyr_2tex_blend_tnt.sps", 0))
			{
				decalType = GTAV_MAT_TERRAIN_4LYR;
			}
			else if (spsHash == GetHashKey("trees.sps", 0) ||
				spsHash == GetHashKey("trees_tnt.sps", 0) ||
				spsHash == GetHashKey("trees_normal.sps", 0) ||
				spsHash == GetHashKey("trees_normal_tnt.sps", 0) ||
				spsHash == GetHashKey("trees_normal_spec.sps", 0) ||
				spsHash == GetHashKey("trees_normal_spec_tnt.sps", 0) ||
				spsHash == GetHashKey("trees_normal_diffspec.sps", 0) ||
				spsHash == GetHashKey("trees_normal_diffspec_tnt.sps", 0))
			{
				decalType = GTAV_MAT_TREES;
			}
		}

		if (hash == GetHashKey("normal_decal", 0) ||
			hash == GetHashKey("normal_decal_tnt", 0) ||
			hash == GetHashKey("normal_spec_decal", 0) ||
			hash == GetHashKey("normal_spec_decal_tnt", 0))
		{
			decalType = GTAV_MAT_NORMAL_DECAL;
		}
		else if (hash == GetHashKey("decal", 0) ||
			hash == GetHashKey("decal_tnt", 0) ||
			hash == GetHashKey("normal_decal", 0) ||
			hash == GetHashKey("normal_spec_decal", 0) ||
			hash == GetHashKey("decal_glue", 0) ||
			hash == GetHashKey("decal_spec_only", 0) ||
			hash == GetHashKey("decal_amb_only", 0))
		{
			decalType = GTAV_MAT_DECAL_ALPHA;
		}
		else if (hash == GetHashKey("decal_dirt", 0) ||
			hash == GetHashKey("decal_shadow", 0))
		{
			decalType = GTAV_MAT_DECAL_DIRT;
		}
		else if (hash == GetHashKey("terrain_cb_w_4lyr_2tex", 0) ||
			hash == GetHashKey("terrain_cb_w_4lyr_2tex_pxm", 0) ||
			hash == GetHashKey("terrain_cb_w_4lyr", 0) ||
			hash == GetHashKey("terrain_cb_w_4lyr_tnt", 0) ||
			hash == GetHashKey("terrain_cb_w_4lyr_cm", 0) ||
			hash == GetHashKey("terrain_cb_w_4lyr_cm_tnt", 0) ||
			hash == GetHashKey("terrain_cb_4lyr", 0) ||
			hash == GetHashKey("terrain_cb_4lyr_cm", 0) ||
			hash == GetHashKey("terrain_cb_4lyr_cm_tnt", 0) ||
			hash == GetHashKey("terrain_cb_w_4lyr_2tex_blend", 0) ||
			hash == GetHashKey("terrain_cb_w_4lyr_2tex_blend_tnt", 0))
		{
			decalType = GTAV_MAT_TERRAIN_4LYR;
		}

		else if (hash == GetHashKey("cutout", 0) ||
			hash == GetHashKey("normal_cutout", 0) ||
			hash == GetHashKey("cutout_tnt", 0) ||
			hash == GetHashKey("normal_cutout_tnt", 0))
		{
			decalType = GTAV_MAT_CUTOUT;
		}
		else if (hash == GetHashKey("normal", 0) ||
			hash == GetHashKey("normal_spec", 0) ||
			hash == GetHashKey("normal_spec_tnt", 0) ||
			hash == GetHashKey("normal_spec_pxm", 0) ||
			hash == GetHashKey("normal_tnt", 0) ||
			hash == GetHashKey("normal_detail", 0) ||
			hash == GetHashKey("normal_detail_tnt", 0) ||
			hash == GetHashKey("normal_spec_detail", 0) ||
			hash == GetHashKey("normal_spec_detail_tnt", 0) ||
			hash == GetHashKey("spec", 0) ||
			hash == GetHashKey("spec_tnt", 0))
		{
			decalType = GTAV_MAT_NORMAL_SPEC;
		}
		else if (hash == GetHashKey("cable", 0) ||
			hash == GetHashKey("cable_tnt", 0))
		{
			decalType = GTAV_MAT_CABLE;
		}
		else if (hash == GetHashKey("trees", 0) ||
			hash == GetHashKey("trees_tnt", 0) ||
			hash == GetHashKey("trees_normal", 0) ||
			hash == GetHashKey("trees_normal_tnt", 0) ||
			hash == GetHashKey("trees_normal_spec", 0) ||
			hash == GetHashKey("trees_normal_spec_tnt", 0) ||
			hash == GetHashKey("trees_normal_diffspec", 0) ||
			hash == GetHashKey("trees_normal_diffspec_tnt", 0))
		{
			decalType = GTAV_MAT_TREES;
		}
		if (hash == GetHashKey("normal_decal", 0) ||
			hash == GetHashKey("normal_spec_decal", 0) ||
			hash == GetHashKey("normal_spec_decal_tnt", 0))
		{
			decalType = GTAV_MAT_NORMAL_DECAL;
		}

		// Проверяем наличие _tnt в шейдере
		if (hash == GetHashKey("default_tnt", 0) ||
			hash == GetHashKey("normal_tnt", 0) ||
			hash == GetHashKey("normal_spec_tnt", 0) ||
			hash == GetHashKey("normal_detail_tnt", 0) ||
			hash == GetHashKey("normal_spec_detail_tnt", 0) ||
			hash == GetHashKey("normal_spec_decal_tnt", 0) ||
			hash == GetHashKey("spec_tnt", 0) ||
			hash == GetHashKey("cutout_tnt", 0) ||
			hash == GetHashKey("normal_cutout_tnt", 0) ||
			hash == GetHashKey("decal_tnt", 0) ||
			hash == GetHashKey("cable_tnt", 0) ||
			hash == GetHashKey("trees_tnt", 0) ||
			hash == GetHashKey("trees_lod_tnt", 0) ||
			hash == GetHashKey("trees_normal_spec_tnt", 0) ||
			hash == GetHashKey("trees_normal_diffspec_tnt", 0) ||
			hash == GetHashKey("normal_spec_decal_tnt", 0) ||
			hash == GetHashKey("terrain_cb_w_4lyr_tnt", 0) ||
			hash == GetHashKey("terrain_cb_w_4lyr_cm_tnt", 0) ||
			hash == GetHashKey("terrain_cb_4lyr_cm_tnt", 0) ||
			hash == GetHashKey("terrain_cb_w_4lyr_2tex_blend_tnt", 0))
		{
			chunkData.hdr.flags |= GTAV_FLAG_HAS_TINT;
		}

		chunkData.hdr.decalType = decalType;

		if (*name != '\0')
			_StreamData.textured = 1;
		else
			_StreamData.textured = 0;
		_StreamData.color = color;
		if (hash == GetHashKey("trees_lod", 0) || hash == GetHashKey("trees_lod_tnt", 0) || hash == GetHashKey("trees_lod2d", 0) || hash == GetHashKey("trees_lod2", 0))
			_StreamData.color.alpha = 0;
		_StreamData.flags = 0;
		_StreamData.unused = 0;
		_StreamData.surfaceProps.specular = 0.0f;
		_StreamData.surfaceProps.ambient = 1.0f;
		_StreamData.surfaceProps.diffuse = 1.0f;
		texture.Set(name);
		matID = id;
		numTris = 0;
	}

	bool HasCustomChunk()
	{
		return (decalType != GTAV_MAT_DEFAULT || chunkData.hdr.decalType != GTAV_MAT_DEFAULT || chunkData.hdr.flags != 0);
	}

	bool Write(RwStream* stream)
	{
		if (!gtaRwStreamWriteVersionedChunkHeader(stream, rwID_MATERIAL, GetStreamSize(), 0x36003, 0xFFFF))
			return false;
		if (!gtaRwStreamWriteVersionedChunkHeader(stream, rwID_STRUCT, 28, 0x36003, 0xFFFF))
			return false;
		if (!gtaRwStreamWrite(stream, &_StreamData, 28))
			return false;
		if (_StreamData.textured)
		{
			if (!texture.Write(stream))
				return false;
		}
		if (HasCustomChunk())
		{
			unsigned int chunkBytes = sizeof(GtaVFullChunk); // 216 байт
			if (!gtaRwStreamWriteVersionedChunkHeader(stream, rwID_EXTENSION, chunkBytes + 12, 0x36003, 0xFFFF))
				return false;
			if (!gtaRwStreamWriteVersionedChunkHeader(stream, rwID_GTAV_DECAL_PLUGIN, chunkBytes, 0x36003, 0xFFFF))
				return false;
			if (!gtaRwStreamWrite(stream, &chunkData, chunkBytes))
				return false;
		}
		else
		{
			if (!gtaRwStreamWriteVersionedChunkHeader(stream, rwID_EXTENSION, 0, 0x36003, 0xFFFF))
				return false;
		}
		return true;
	}

	unsigned int GetStreamSize()
	{
		unsigned int size = 40 + 12;
		if (_StreamData.textured)
			size += 12 + texture.GetStreamSize();
		if (HasCustomChunk())
			size += sizeof(GtaVFullChunk) + 12;
		return size;
	}
};