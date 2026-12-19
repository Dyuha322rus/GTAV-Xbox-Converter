#include "ModelReader.h"
#include "CClump.h"
#include "FileReader.h"
#include "TextureReader.h"
#include "CTexDictionary.h"
#include "IdeWplReader.h"
#include "CollisionModel.h"
#include "FileSearch.h"
#include "Hash.h"
#include "Paths.h"
#include "Optimise.h"
#include "LogFile.h"
#include "ModelReader.h"
#include "CClump.h"
#include "GtaColFile.h"
#define DEL_ARRAY(array) if (array){/*return;*/delete[] array;array = NULL;}
#define DEL(array) if (array){/*return;*/delete array;array = NULL; }

struct CShaderName
{
	unsigned int hash;
	char name[100];
};
bool bDebug = false;
std::vector<CShaderName> shaderNames;

char noName[] = "__UNKNOWN_SHADER__";

void GetShaders(char* fileName)
{
	CShaderName shader;
	_splitpath_s(fileName, NULL, 0, NULL, 0, shader.name, 100, NULL, 0);
	shader.hash = GetHashKey(shader.name, 0);
	shaderNames.push_back(shader);
}

char* GetShaderName(unsigned int hash)
{
	for (UINT i = 0; i < shaderNames.size(); i++)
	{
		if (shaderNames[i].hash == hash)
			return shaderNames[i].name;
	}
	return noName;
}

const char* ResolveShaderName(unsigned int nameHash, unsigned int spsHash = 0)
{
	char* fromFolder = GetShaderName(nameHash);
	if (strcmp(fromFolder, noName) != 0)
		return fromFolder;

	// Сначала проверяем точный хэш пресета .sps (отличает cutout.sps от default.sps)
	if (spsHash != 0) {
		static const char* kKnownSps[] = {
			"cutout.sps", "normal_cutout.sps", "cutout_tnt.sps", "normal_cutout_tnt.sps",
			"default.sps", "default_tnt.sps",
			"normal.sps", "normal_tnt.sps", "normal_spec.sps", "normal_spec_tnt.sps", "normal_spec_pxm.sps",
			"decal.sps", "decal_tnt.sps", "normal_decal.sps", "normal_spec_decal.sps",
			"decal_dirt.sps", "decal_shadow.sps", "decal_glue.sps", "decal_spec_only.sps", "decal_amb_only.sps",
			"spec.sps", "spec_tnt.sps", "normal_detail.sps", "normal_detail_tnt.sps", "normal_spec_detail.sps", "normal_spec_detail_tnt.sps",
			"cable.sps", "cable_tnt.sps", "terrain_cb_w_4lyr.sps", "terrain_cb_w_4lyr_tnt.sps", "terrain_cb_w_4lyr_cm.sps", "terrain_cb_w_4lyr_cm_tnt.sps",
			"terrain_cb_4lyr.sps", "terrain_cb_4lyr_cm.sps", "terrain_cb_4lyr_cm_tnt.sps",
			"terrain_cb_w_4lyr_2tex.sps", "terrain_cb_w_4lyr_2tex_pxm.sps",
			"terrain_cb_w_4lyr_2tex_blend.sps", "terrain_cb_w_4lyr_2tex_blend_tnt.sps", "normal_decal_tnt.sps",
			"trees.sps", "trees_tnt.sps", "trees_normal.sps", "trees_normal_tnt.sps",
			"trees_normal_spec.sps", "trees_normal_spec_tnt.sps", "trees_normal_diffspec.sps", "trees_normal_diffspec_tnt.sps"
		};
		for (const char* sps : kKnownSps) {
			if (GetHashKey((char*)sps, 0) == spsHash)
				return sps;
		}
	}

	static const char* kKnownShaders[] = {
		"default", "default_tnt",
		"normal", "normal_tnt", "normal_spec", "normal_spec_tnt", "normal_spec_pxm",
		"decal", "decal_tnt", "normal_decal", "normal_spec_decal",
		"decal_dirt", "decal_shadow", "decal_glue", "decal_spec_only", "decal_amb_only",
		"cutout", "normal_cutout", "cutout_tnt", "normal_cutout_tnt",
		"terrain_cb_w_4lyr", "terrain_cb_w_4lyr_2tex", "terrain_cb_w_4lyr_2tex_pxm",
		"terrain_cb_4lyr", "terrain_cb_w_4lyr_2tex_blend", "terrain_cb_w_4lyr_2tex_blend_tnt",
		"terrain_cb_w_4lyr_tnt", "terrain_cb_w_4lyr_cm", "terrain_cb_w_4lyr_cm_tnt",
		"terrain_cb_4lyr_cm", "terrain_cb_4lyr_cm_tnt",
		"emissive", "emissivenight", "glass", "glass_pv", "glass_env", "glass_spec",
		"trees", "trees_tnt", "trees_lod", "trees_lod_tnt", "trees_normal", "trees_normal_spec", "trees_normal_diffspec_tnt",
		"spec", "spec_tnt", "normal_detail", "normal_detail_tnt", "normal_spec_detail", "normal_spec_detail_tnt", "cable", "cable_tnt", "normal_decal_tnt",
		"trees_normal_tnt", "trees_normal_spec_tnt", "trees_normal_diffspec"
	};

	for (const char* name : kKnownShaders) {
		if (GetHashKey((char*)name, 0) == nameHash)
			return name;
	}
	return noName;
}

RSC_DRAWABLE XDrawableReadHeader(CResource* XdrFile)
{
	RSC_DRAWABLE Drawable;
	XdrFile->ReadCpu(&Drawable, sizeof(RSC_DRAWABLE));
	// Wiggle it!
	Drawable.SwapData();
	return Drawable;
}

RSC_DRAWABLE XDrawableReadHeaderAtPtr(CResource* XdrFile, RSC_POINTER Ptr)
{
	RSC_DRAWABLE Drawable;
	XdrFile->ReadAtPointer(Ptr, &Drawable, sizeof(RSC_DRAWABLE));
	// Wiggle it!
	Drawable.SwapData();
	return Drawable;
}

void XDrawableDebugHeader(RSC_DRAWABLE* Drawable) {
	if (bDebug) {
		printf("Reading Xenon Drawable Object\n");
		printf("Bounding Box Info:\n");
		printf("Min AABB: %f, %f, %f.\n", Drawable->aabbMin.x, Drawable->aabbMin.y, Drawable->aabbMin.z);
		printf("Max AABB: %f, %f, %f.\n", Drawable->aabbMax.x, Drawable->aabbMax.y, Drawable->aabbMax.z);
		printf("Center: %f, %f, %f.\n", Drawable->center.x, Drawable->center.y, Drawable->center.z);
		printf("Radius: %f.\n", Drawable->center.w);
	}
}
void XDrawableDebugModelInfo(RSC_MODEL* Model, int nId) {
	if (bDebug) {
		printf("Reading Xenon Drawable Object Model %i\n", nId);
		printf("Geometry Count: %i\n", Model->geometriesCount);
	}
}

RSC_COLLECTION XDrawableReadPtrCollectionAtPtr(CResource* XdrFile, RSC_POINTER Ptr)
{
	RSC_COLLECTION PtrCollection;
	XdrFile->ReadAtPointer(Ptr, &PtrCollection, sizeof(RSC_COLLECTION));
	PtrCollection.SwapData();
	return PtrCollection;
}

CFrame XDrawableToDrawableGetFrame(int nID, char* sName)
{
	CFrame Frame;

	Frame.parentFrame = nID == 0 ? -1 : 0;
	Frame.matrixFlags = 0;
	if (strlen(sName) <= 21)
		strcpy_s(Frame.name, sizeof(Frame.name), sName);
	else
		strcpy_s(Frame.name, sizeof(Frame.name), "tomuchsymbols");
	if (nID != 0)
		_snprintf_s(Frame.name, sizeof(Frame.name), _TRUNCATE, "%s%d", Frame.name, nID + 1);

	return Frame;
}

CModelInstance XDrawableToDrawableGetAtomicInfo(RSC_DRAWABLE* DrawableHeader)
{
	CModelInstance AtomicHeader;
	AtomicHeader.bbox.aabbMax = *(Vector3*)&DrawableHeader->aabbMax;
	AtomicHeader.bbox.aabbMin = *(Vector3*)&DrawableHeader->aabbMin;
	AtomicHeader.bsphere.center = *(Vector3*)&DrawableHeader->center;
	AtomicHeader.bsphere.radius = DrawableHeader->center.w;
	return AtomicHeader;
}

CRageGeometry XDrawableToDrawableGetGeometry(CResource* XdrFile, RSC_GEOMETRY* XGeometry, UINT nShaderID) {
	CRageGeometry outGeometry;
	RSC_INDEXBUFFER iBuffer;
	RSC_VERTEXBUFFER vBuffer;

	outGeometry.facesCount = XGeometry->faceCount;
	outGeometry.indexBuffer = new unsigned short[XGeometry->indexCount];

	XdrFile->ReadAtPointer(XGeometry->indexBuffers[0], &iBuffer, sizeof(RSC_INDEXBUFFER));
	iBuffer.SwapData();

	XdrFile->ReadAtPointer(iBuffer.indexData, outGeometry.indexBuffer, XGeometry->indexCount * 2);
	for (UINT k = 0; k < XGeometry->indexCount; k++)
		SwapEndian(outGeometry.indexBuffer[k]);

	outGeometry.indexCount = XGeometry->indexCount;
	outGeometry.indicesPerFace = XGeometry->indicesPerFace;
	XdrFile->ReadAtPointer(XGeometry->vertexBuffers[0], &vBuffer, sizeof(RSC_VERTEXBUFFER));
	vBuffer.SwapData();

	outGeometry.vertexBuffer = new unsigned char[vBuffer.vertexSize * XGeometry->vertexCount];
	XdrFile->ReadAtPointer(vBuffer.vertexData, outGeometry.vertexBuffer, vBuffer.vertexSize * XGeometry->vertexCount);

	XdrFile->ReadAtPointer(vBuffer.declaration, &outGeometry.rageDeclaration, sizeof(grcVertexDeclaration));
	outGeometry.rageDeclaration.SwapData();

	outGeometry.shaderId = nShaderID;
	outGeometry.vertexCount = XGeometry->vertexCount;
	return outGeometry;
}

CMaterial XDrawableToDrawableGetMaterial(CResource* XDRFile, RSC_TEXTURE_V* Texture, UINT xShaderNameHash) {
	CMaterial outMat;
	if (Texture && XDRFile) {
		char temp[512];
		XDRFile->ReadStringAtPointer(Texture->GetName(), temp, 200);
		outMat.Set(temp, CColor(255, 255, 255, 255), xShaderNameHash);
	}
	else
		outMat.Set("\0", CColor(255, 255, 255, 255), xShaderNameHash);
	strcpy_s(outMat.shaderName, GetShaderName(xShaderNameHash));
	return outMat;
}

BOOL DirectoryExists(LPCTSTR szPath)
{
	DWORD dwAttrib = GetFileAttributes(szPath);

	return (dwAttrib != INVALID_FILE_ATTRIBUTES &&
		(dwAttrib & FILE_ATTRIBUTE_DIRECTORY));
}

int GetGPUDataOffset(int offs) {
	return ((offs >> 8) << 16) >> 8;
}

void DoTheSwizzle(unsigned char* img, int size) {
	for (int i = 0; i < size; i += 4)
	{
		int tmp[2];
		tmp[0] = img[i];
		tmp[1] = img[i + 1];
		img[i] = img[i + 2];
		img[i + 1] = img[i + 3];
		img[i + 2] = tmp[0];
		img[i + 3] = tmp[1];
	}
}

void XDrawableConvertInternalTexDict(CResource* XDRFile, RSC_SHADERGOUP* shaderGroup, char* name) {
	CTexDictionary txd;
	CImage image;
	RSC_TEXTURE_V* texRsc;
	RSC_TXD txdRsc;
	RSC_POINTER* texturesPtrs;
	char temp[1024];
	if (shaderGroup->texDictionary.dataType)
	{
		//FileLOG(f, " This file has internal TXD\n");
		// generate a name for internal txd
		strcat(name, ".internal.txd");
		LOG(" Working on internal TXD (%s)\n", name);
		texRsc = new RSC_TEXTURE_V;
		XDRFile->ReadAtPointer(shaderGroup->texDictionary, &txdRsc, sizeof(RSC_TXD));
		txdRsc.SwapData();
		//FileLOG(f, "  Num textures in TXD: %d\n", txdRsc.count);
		//wdrFile.IsPointerValid(txdRsc.texturesPtrs, true);
		texturesPtrs = new RSC_POINTER[txdRsc.dwTextureCount];
		LOG("  Total textures in txd: %d\n", txdRsc.dwTextureCount);
		if (txdRsc.dwTextureCount > 0)
		{
			XDRFile->ReadAtPointer(txdRsc.texturesPtrs, texturesPtrs, txdRsc.dwTextureCount * 4);
			for (int i = 0; i < txdRsc.dwTextureCount; i++)
			{
				texRsc->SaveVtable();
				SwapEndian(texturesPtrs[i]);
				XDRFile->ReadAtPointer(texturesPtrs[i], texRsc, sizeof(RSC_TEXTURE_V));
				texRsc->SwapData();
				texRsc->ResetVtable();
				XDRFile->ReadStringAtPointer(texRsc->GetName(), image.name, 200);
				//FileLOG(f, "   Texture %d %s Width %d Height %d Levels %d\n",
				//	i, image.name, texRsc->width, texRsc->height, texRsc->levels);
				image.nameLength = XDRFile->ReadStringAtPointer(texRsc->GetName(), image.name, 200);
				if (!strncmp(image.name, "pack:/", 6))
				{
					strcpy(temp, image.name);
					strcpy(image.name, &temp[6]);
					image.nameLength -= 6;
				}
				if (!strcmp(&image.name[image.nameLength - 5], ".dds"))
				{
					image.name[image.nameLength - 5] = '\0';
					image.nameLength -= 4;
				}
				image.format = (D3DFORMAT)texRsc->GetFormat();
				image.height = texRsc->GetHeight();
				image.width = texRsc->GetWidth();
				image.levels = texRsc->GetLevels();
				image.stride = image.width / 2;
				// calculate pixelDataSize
				image.pixelsSize = image.stride * image.height;
				/*for (int j = 2; j <= image.levels; j++)
					image.pixelsSize += (image.stride * image.height) >> ((j - 1) * 2);*/
				image.pixels = new unsigned char[image.pixelsSize];
				int offset;
				texRsc->pD3DTexture.offset += 32;
				XDRFile->ReadAtPointer(texRsc->pD3DTexture, &offset, 4);
				SwapEndian(offset);
				offset = GetGPUDataOffset(offset);
				texRsc->pD3DTexture.dataType = RSC_GPU_DATA;
				texRsc->pD3DTexture.offset = offset;
				XDRFile->ReadAtPointer(texRsc->GetPixelData(), image.pixels, image.pixelsSize);
				DoTheSwizzle(image.pixels, image.pixelsSize);
				if (!txd.images.empty())
				{
					txd.Build(name);
				}
				delete texRsc;
				delete[] texturesPtrs;
			}
		}
		txd.Build(name);
		delete texRsc;
		delete[] texturesPtrs;
	}
}

struct ExtractedColMesh {
	std::vector<Vector3> vertices;
	std::vector<ColTriangle> triangles;
};

static inline uint32_t SwapU32(uint32_t v) { return _byteswap_ulong(v); }
static inline uint16_t SwapU16(uint16_t v) { return _byteswap_ushort(v); }
static inline int16_t SwapS16(int16_t v) { return (int16_t)_byteswap_ushort((uint16_t)v); }
static inline float SwapF32(uint32_t raw) {
	uint32_t s = _byteswap_ulong(raw);
	float f;
	memcpy(&f, &s, 4);
	return f;
}

static Vector3 TransformPoint3x4(const Vector3& p, const float m[16]) {
	// RAGE Matrix34 (4x4 с w в 4-м компоненте каждой строки/столбца: right, up, at, pos)
	return Vector3(
		p.x * m[0] + p.y * m[4] + p.z * m[8] + m[12],
		p.x * m[1] + p.y * m[5] + p.z * m[9] + m[13],
		p.x * m[2] + p.y * m[6] + p.z * m[10] + m[14]
	);
}

static void AddBoxTriangles(ExtractedColMesh& out, const Vector3& bMin, const Vector3& bMax, const float* mat34) {
	Vector3 corners[8] = {
		{ bMin.x, bMin.y, bMin.z }, { bMax.x, bMin.y, bMin.z },
		{ bMax.x, bMax.y, bMin.z }, { bMin.x, bMax.y, bMin.z },
		{ bMin.x, bMin.y, bMax.z }, { bMax.x, bMin.y, bMax.z },
		{ bMax.x, bMax.y, bMax.z }, { bMin.x, bMax.y, bMax.z }
	};
	unsigned int baseV = (unsigned int)out.vertices.size();
	for (int i = 0; i < 8; i++) {
		out.vertices.push_back(mat34 ? TransformPoint3x4(corners[i], mat34) : corners[i]);
	}
	const uint16_t boxIndices[36] = {
		0, 1, 2,  0, 2, 3, // bottom
		4, 6, 5,  4, 7, 6, // top
		0, 5, 1,  0, 4, 5, // front
		2, 7, 3,  2, 6, 7, // back
		1, 6, 2,  1, 5, 6, // right
		3, 4, 0,  3, 7, 4  // left
	};

	for (int t = 0; t < 12; t++) {
		ColTriangle tri;
		tri.a = (unsigned short)(baseV + boxIndices[t * 3 + 0]);
		tri.b = (unsigned short)(baseV + boxIndices[t * 3 + 1]);
		tri.c = (unsigned short)(baseV + boxIndices[t * 3 + 2]);
		tri.material = 0;
		tri.lighting = 255;
		out.triangles.push_back(tri);
	}
}

static void AddCylinderTriangles(ExtractedColMesh& out, const Vector3& bMin, const Vector3& bMax, const float* mat34) {
	Vector3 center((bMin.x + bMax.x) * 0.5f, (bMin.y + bMax.y) * 0.5f, (bMin.z + bMax.z) * 0.5f);
	float rx = (bMax.x - bMin.x) * 0.5f;
	float ry = (bMax.y - bMin.y) * 0.5f;
	float hz = (bMax.z - bMin.z) * 0.5f;
	if (hz < 0.03f) hz = 0.03f;

	const int N = 8;
	unsigned int baseV = (unsigned int)out.vertices.size();
	for (int ring = 0; ring < 2; ring++) {
		float z = (ring == 0) ? (center.z - hz) : (center.z + hz);
		for (int i = 0; i < N; i++) {
			float ang = (float)i * (6.2831853f / (float)N);
			Vector3 pt(center.x + cosf(ang) * rx, center.y + sinf(ang) * ry, z);
			out.vertices.push_back(mat34 ? TransformPoint3x4(pt, mat34) : pt);
		}
	}
	Vector3 cBot(center.x, center.y, center.z - hz);
	Vector3 cTop(center.x, center.y, center.z + hz);
	out.vertices.push_back(mat34 ? TransformPoint3x4(cBot, mat34) : cBot);
	out.vertices.push_back(mat34 ? TransformPoint3x4(cTop, mat34) : cTop);

	for (int i = 0; i < N; i++) {
		int next = (i + 1) % N;
		ColTriangle tBot = { (unsigned short)(baseV + 2 * N), (unsigned short)(baseV + next), (unsigned short)(baseV + i), 0, 255 };
		ColTriangle tTop = { (unsigned short)(baseV + 2 * N + 1), (unsigned short)(baseV + N + i), (unsigned short)(baseV + N + next), 0, 255 };
		ColTriangle tSide1 = { (unsigned short)(baseV + i), (unsigned short)(baseV + next), (unsigned short)(baseV + N + next), 0, 255 };
		ColTriangle tSide2 = { (unsigned short)(baseV + i), (unsigned short)(baseV + N + next), (unsigned short)(baseV + N + i), 0, 255 };
		out.triangles.push_back(tBot);
		out.triangles.push_back(tTop);
		out.triangles.push_back(tSide1);
		out.triangles.push_back(tSide2);
	}
}


static void ExtractPhBoundRecursive(CResource* res, RSC_POINTER boundPtr, const float* parentMat34, ExtractedColMesh& out, int depth = 0) {
	if (!res || boundPtr.dataType != 5 || depth > 8) return;

	uint8_t hdr[0xD0] = { 0 };
	res->ReadAtPointer(boundPtr, hdr, sizeof(hdr));

	uint8_t boundType = hdr[0x08];
	Vector3 boxMax(SwapF32(*(uint32_t*)(hdr + 0x10)), SwapF32(*(uint32_t*)(hdr + 0x14)), SwapF32(*(uint32_t*)(hdr + 0x18)));
	Vector3 boxMin(SwapF32(*(uint32_t*)(hdr + 0x20)), SwapF32(*(uint32_t*)(hdr + 0x24)), SwapF32(*(uint32_t*)(hdr + 0x28)));

	if (boundType == 10) { // phBoundComposite (Xbox 360: +0x60 pBounds, +0x64 pMatrices, +0x78 numBounds)
		RSC_POINTER pBoundsArr = *(RSC_POINTER*)(hdr + 0x60);
		RSC_POINTER pMatsArr = *(RSC_POINTER*)(hdr + 0x64);
		SwapEndian(pBoundsArr);
		SwapEndian(pMatsArr);
		uint16_t numBounds = SwapU16(*(uint16_t*)(hdr + 0x78));

		if (pBoundsArr.dataType == 5 && numBounds > 0 && numBounds < 256) {
			std::vector<RSC_POINTER> childPtrs(numBounds);
			res->ReadAtPointer(pBoundsArr, childPtrs.data(), numBounds * sizeof(RSC_POINTER));

			std::vector<float> childMats(numBounds * 16, 0.0f);
			if (pMatsArr.dataType == 5) {
				std::vector<uint32_t> rawMats(numBounds * 16);
				res->ReadAtPointer(pMatsArr, rawMats.data(), numBounds * 64);
				for (size_t k = 0; k < rawMats.size(); k++) {
					childMats[k] = SwapF32(rawMats[k]);
				}
			}

			for (uint16_t i = 0; i < numBounds; i++) {
				SwapEndian(childPtrs[i]);
				const float* useMat = (pMatsArr.dataType == 5) ? &childMats[i * 16] : parentMat34;
				ExtractPhBoundRecursive(res, childPtrs[i], useMat, out, depth + 1);
			}
		}
		return;
	}

	if (boundType == 4 || boundType == 8) { // phBoundGeometry / phBoundBVH (Xbox 360 точные смещения)
		RSC_POINTER pPolys = *(RSC_POINTER*)(hdr + 0x6C);
		SwapEndian(pPolys);
		Vector3 quantum(SwapF32(*(uint32_t*)(hdr + 0x70)), SwapF32(*(uint32_t*)(hdr + 0x74)), SwapF32(*(uint32_t*)(hdr + 0x78)));
		Vector3 offset(SwapF32(*(uint32_t*)(hdr + 0x80)), SwapF32(*(uint32_t*)(hdr + 0x84)), SwapF32(*(uint32_t*)(hdr + 0x88)));
		RSC_POINTER pVerts = *(RSC_POINTER*)(hdr + 0x90);
		SwapEndian(pVerts);
		uint32_t numVerts = SwapU32(*(uint32_t*)(hdr + 0x9C));
		uint32_t numPolys = SwapU32(*(uint32_t*)(hdr + 0xA0));

		if (pVerts.dataType != 5 || pPolys.dataType != 5 || numVerts == 0 || numPolys == 0 || numVerts > 65000 || numPolys > 65000) {
			AddBoxTriangles(out, boxMin, boxMax, parentMat34);
			return;
		}

		// В RAGE Xbox 360 квантованные вершины phBoundGeometry/BVH идут по 6 байт (int16 x, y, z)
		std::vector<int16_t> rawVerts(numVerts * 3);
		res->ReadAtPointer(pVerts, rawVerts.data(), numVerts * 6);

		unsigned int baseV = (unsigned int)out.vertices.size();
		for (uint32_t v = 0; v < numVerts; v++) {
			float vx = (float)SwapS16(rawVerts[v * 3 + 0]) * quantum.x + offset.x;
			float vy = (float)SwapS16(rawVerts[v * 3 + 1]) * quantum.y + offset.y;
			float vz = (float)SwapS16(rawVerts[v * 3 + 2]) * quantum.z + offset.z;
			Vector3 pt(vx, vy, vz);
			out.vertices.push_back(parentMat34 ? TransformPoint3x4(pt, parentMat34) : pt);
		}


		std::vector<uint8_t> rawPolys(numPolys * 16);
		res->ReadAtPointer(pPolys, rawPolys.data(), numPolys * 16);

		for (uint32_t p = 0; p < numPolys; p++) {
			const uint8_t* poly = &rawPolys[p * 16];
			uint32_t word0 = SwapU32(*(const uint32_t*)(poly + 0));
			uint8_t primType = (boundType == 8) ? (word0 & 0x7) : 0;

			if (primType == 0) {
				uint16_t v0 = SwapU16(*(const uint16_t*)(poly + 0x04)) & 0x7FFF;
				uint16_t v1 = SwapU16(*(const uint16_t*)(poly + 0x06)) & 0x7FFF;
				uint16_t v2 = SwapU16(*(const uint16_t*)(poly + 0x08)) & 0x7FFF;

				if (v0 < numVerts && v1 < numVerts && v2 < numVerts) {
					ColTriangle t1;
					t1.a = (unsigned short)(baseV + v0);
					t1.b = (unsigned short)(baseV + v2);
					t1.c = (unsigned short)(baseV + v1);
					t1.material = 0;
					t1.lighting = 255;
					out.triangles.push_back(t1);
				}
			}

			else if (primType == 3) {
				uint16_t v0 = SwapU16(*(const uint16_t*)(poly + 0x02));
				uint16_t v1 = SwapU16(*(const uint16_t*)(poly + 0x04));
				uint16_t v2 = SwapU16(*(const uint16_t*)(poly + 0x06));
				uint16_t v3 = SwapU16(*(const uint16_t*)(poly + 0x08));
				if (v0 < numVerts && v1 < numVerts && v2 < numVerts && v3 < numVerts) {
					Vector3 p0 = out.vertices[baseV + v0];
					Vector3 p1 = out.vertices[baseV + v1];
					Vector3 p2 = out.vertices[baseV + v2];
					Vector3 p3 = out.vertices[baseV + v3];
					Vector3 bMin = p0;
					Vector3 bMax = p0;
					Vector3 pts[3] = { p1, p2, p3 };
					for (int k = 0; k < 3; k++) {
						if (pts[k].x < bMin.x) bMin.x = pts[k].x;
						if (pts[k].y < bMin.y) bMin.y = pts[k].y;
						if (pts[k].z < bMin.z) bMin.z = pts[k].z;
						if (pts[k].x > bMax.x) bMax.x = pts[k].x;
						if (pts[k].y > bMax.y) bMax.y = pts[k].y;
						if (pts[k].z > bMax.z) bMax.z = pts[k].z;
					}
					AddBoxTriangles(out, bMin, bMax, nullptr);
				}
			}
		}
		return;
	}

	// Для phBoundBox (3), phBoundSphere (0), phBoundCapsule (1) — строим бокс по boxMin / boxMax
	if (boundType == 2 || boundType == 9) { // phBoundCylinder / phBoundDisc (вентиляторы сверху)
		AddCylinderTriangles(out, boxMin, boxMax, parentMat34);
		return;
	}

	AddBoxTriangles(out, boxMin, boxMax, parentMat34);

}


void GenerateConvertCollision(CResource* XDRFile, char* colName, char* nameHash, CClump* clump, RSC_DRAWABLE* DrawableHeader, bool bEmpty, bool isFrag = false) {
	char colHelper[64];
	if (strrchr(colName, '\\')) strrchr(colName, '\\')[0] = '\0';
	strcat(colName, ".col");
	_splitpath(colName, NULL, NULL, colHelper, NULL);
	if (strrchr(colName, '\\')) strrchr(colName, '\\')[1] = '\0';
	strcat(colName, colHelper);
	strcat(colName, "\\");
	strcat(colName, colHelper);
	strcat(colName, ".col");

	if (clump->frames.empty() || clump->frames.front().atomics.empty()) {
		return;
	}

	// Если в XDR / XFT есть встроенная коллизия (pBounds), извлекаем её в COL3
	if (XDRFile && DrawableHeader->pBounds.dataType == 5) {
		ExtractedColMesh colMesh;
		ExtractPhBoundRecursive(XDRFile, DrawableHeader->pBounds, nullptr, colMesh, 0);

		if (!colMesh.vertices.empty() && !colMesh.triangles.empty()) {
			GtaColFile colFile;
			colFile.SetModelInfo(nameHash, 20000);
			colFile.InitStatic((unsigned int)colMesh.triangles.size(), (unsigned int)colMesh.vertices.size());

			for (size_t v = 0; v < colMesh.vertices.size(); v++) {
				int ix = (int)roundf(colMesh.vertices[v].x * 128.0f);
				int iy = (int)roundf(colMesh.vertices[v].y * 128.0f);
				int iz = (int)roundf(colMesh.vertices[v].z * 128.0f);
				if (ix < -32767) ix = -32767; else if (ix > 32767) ix = 32767;
				if (iy < -32767) iy = -32767; else if (iy > 32767) iy = 32767;
				if (iz < -32767) iz = -32767; else if (iz > 32767) iz = 32767;
				colFile.col3.vertices[v].x = (short)ix;
				colFile.col3.vertices[v].y = (short)iy;
				colFile.col3.vertices[v].z = (short)iz;
			}

			for (size_t t = 0; t < colMesh.triangles.size(); t++) {
				colFile.col3.faces[t].a = colMesh.triangles[t].a;
				colFile.col3.faces[t].b = colMesh.triangles[t].b;
				colFile.col3.faces[t].c = colMesh.triangles[t].c;
				colFile.col3.faces[t].material = colMesh.triangles[t].material;
				colFile.col3.faces[t].lighting = colMesh.triangles[t].lighting;
			}

			colFile.Optimize();
			colFile.col3.hasFaceGroups = false;
			colFile.col3.numFaceGroups = 0;

			// Добавляем 1 ColBox только для .xft пропсов, чтобы динамические объекты (CObject) не проваливались под землю при падении
			/*if (isFrag && colFile.col3.numSpheres == 0) {
				struct RawColSphere {
					Vector3 center;
					float radius;
					unsigned char material;
					unsigned char flag;
					unsigned char brightness;
					unsigned char light;
				};
				float r = 0.15f;
				float z0 = colFile.col3.min.z + r;
				float z1 = colFile.col3.max.z - r;
				if (z1 < z0) z1 = z0;
				float cx = (colFile.col3.min.x + colFile.col3.max.x) * 0.5f;
				float cy = (colFile.col3.min.y + colFile.col3.max.y) * 0.5f;
				float hx = (colFile.col3.max.x - colFile.col3.min.x) * 0.5f - r;
				if (hx < 0.2f) hx = 0.2f;

				RawColSphere* sph = new RawColSphere[3];
				sph[0] = { Vector3(cx - hx, cy, z0), r, 0, 0, 0, 255 };
				sph[1] = { Vector3(cx + hx, cy, z0), r, 0, 0, 0, 255 };
				sph[2] = { Vector3(cx, cy, z1), r, 0, 0, 0, 255 };

				colFile.col3.numSpheres = 3;
				colFile.col3.spheres = sph;
			} */



			if (colFile.col3.numFaces > 0 && colFile.numVertices > 0) {
				char tmpCol[512];
				sprintf_s(tmpCol, "%s.tmp", colName);
				colFile.Write(tmpCol);

				FILE* fTmp = fopen(tmpCol, "rb");
				FILE* fOut = fopen(colName, "ab");
				if (fTmp && fOut) {
					char buf[4096];
					size_t bytesRead;
					while ((bytesRead = fread(buf, 1, sizeof(buf), fTmp)) > 0) {
						fwrite(buf, 1, bytesRead, fOut);
					}
				}
				if (fTmp) fclose(fTmp);
				if (fOut) fclose(fOut);
				DeleteFileA(tmpCol);

				printf("  [COL3] Extracted %u verts, %u tris for %s\n", colFile.numVertices, colFile.col3.numFaces, nameHash);
				return;
			}
		}
	}

	// Если встроенной коллизии нет — записываем пустой COL2 с боксом и сферой
	RwStream* col = gtaRwStreamOpen(rwSTREAMFILENAME, rwSTREAMAPPEND, colName);
	if (!col) return;

	CollisionModel2 colmodel;
	memset(&colmodel, 0, sizeof(CollisionModel2));
	colmodel.fourcc = '2LOC';
	colmodel.flags = 0;
	strcpy_s(colmodel.name, sizeof(colmodel.name), nameHash);
	colmodel.unused = 0;
	colmodel.modelIndex = 20000;
	colmodel.bbox.Set(*(Vector3*)&DrawableHeader->aabbMin, *(Vector3*)&DrawableHeader->aabbMax);
	colmodel.bsphere.center = *(Vector3*)&DrawableHeader->center;
	colmodel.bsphere.radius = DrawableHeader->center.w;
	colmodel.size = sizeof(CollisionModel2) - 8;

	gtaRwStreamWrite(col, &colmodel, sizeof(CollisionModel2));
	gtaRwStreamClose(col, NULL);
}

static inline bool IsValidCpuPtr(const RSC_POINTER& p) {
	return (p.dataType == 5 && p.offset > 0 && p.offset < 0x00800000);
}

void ConvertXDrawableSectionToDFF(CResource* XDRFile, RSC_DRAWABLE* DrawableHeader, char* nameHash, char* name, char* modelName, char* colName, char* fileName, bool bEmpty, bool isFrag = false) {
	RSC_COLLECTION ModelsCollection;
	RSC_POINTER* aModelPtrs;
	RSC_MODEL* aModels;
	RSC_POINTER* aGeometryPtrs;
	RSC_GEOMETRY* aGeometries;
	USHORT* aSMappings;
	CClump clump;

	RSC_SHADERGOUP ShaderGroup;
	RSC_POINTER* aShadersPtrs;
	RSC_SHADERPARAM* aShaderParams;
	RSC_SHADER Shader;
	RSC_TEXTURE_V Texture;
	for (int nLodLevel = 0; nLodLevel < 1; nLodLevel++)
	{
		if (DrawableHeader->pModelCollection[nLodLevel].dataType == 0)
			continue;
		ModelsCollection = XDrawableReadPtrCollectionAtPtr(XDRFile, DrawableHeader->pModelCollection[nLodLevel]);
		if (ModelsCollection.count <= 0)
			continue;
		aModelPtrs = new RSC_POINTER[ModelsCollection.count];
		aModels = new RSC_MODEL[ModelsCollection.count];
		XDRFile->ReadAtPointer(ModelsCollection.listOffset, aModelPtrs, 4 * ModelsCollection.count);
		for (int j = 0; j < ModelsCollection.count; j++)
			SwapEndian(aModelPtrs[j]);
		// Читаем глобальные матрицы костей скелета (если у модели есть pSkeleton)
		std::vector<float> skelGlobalMats;
		uint16_t skelNumBones = 0;
		if (IsValidCpuPtr(DrawableHeader->pSkeleton)) {
			uint32_t skelHdr[16] = { 0 };
			XDRFile->ReadAtPointer(DrawableHeader->pSkeleton, skelHdr, sizeof(skelHdr));
			skelNumBones = SwapU16(*(uint16_t*)((uint8_t*)skelHdr + 0x3A));
			RSC_POINTER pGlobMats;
			*(uint32_t*)&pGlobMats = SwapU32(skelHdr[6]); // +0x18
			if (IsValidCpuPtr(pGlobMats) && skelNumBones > 0 && skelNumBones < 256) {
				std::vector<uint32_t> rawMats(skelNumBones * 16);
				XDRFile->ReadAtPointer(pGlobMats, rawMats.data(), skelNumBones * 64);
				skelGlobalMats.resize(skelNumBones * 16);
				for (size_t m = 0; m < rawMats.size(); m++) {
					skelGlobalMats[m] = SwapF32(rawMats[m]);
				}
			}
		}

		// Создаём ОДИН корневой фрейм и ОДИН общий Atomic (чтобы CBuilding в GTA SA рендерил все части модели)
		clump.frames.push_back(XDrawableToDrawableGetFrame(0, modelName));
		clump.frames[0].atomics.push_back(XDrawableToDrawableGetAtomicInfo(DrawableHeader));

		// Читаем ShaderGroup один раз для всей модели
		bool hasShaders = false;
		if (IsValidCpuPtr(DrawableHeader->pShaders)) {
			XDRFile->ReadAtPointer(DrawableHeader->pShaders, &ShaderGroup, sizeof(RSC_SHADERGOUP));
			ShaderGroup.SwapData();
			if (ShaderGroup.numShaders > 0) {
				aShadersPtrs = new RSC_POINTER[ShaderGroup.numShaders];
				XDRFile->ReadAtPointer(ShaderGroup.shaders, aShadersPtrs, 4 * ShaderGroup.numShaders);
				for (int k = 0; k < ShaderGroup.numShaders; k++)
					SwapEndian(aShadersPtrs[k]);

				for (int mat = 0; mat < ShaderGroup.numShaders; mat++) {
					XDRFile->ReadAtPointer(aShadersPtrs[mat], &Shader, sizeof(RSC_SHADER));
					Shader.SwapData();
					aShaderParams = new RSC_SHADERPARAM[Shader.paramsCount];
					XDRFile->ReadAtPointer(Shader.shaderParams, aShaderParams, 8 * Shader.paramsCount);

					unsigned int maxFloatOffset = 0;
					for (int param = 0; param < Shader.paramsCount; param++) {
						aShaderParams[param].SwapData();
						unsigned char pKind = (aShaderParams[param].type >> 24) & 0xFF;
						if (pKind >= 1 && aShaderParams[param].param.offset > maxFloatOffset) {
							maxFloatOffset = aShaderParams[param].param.offset;
						}
					}

					std::vector<unsigned int> aParamHashes(Shader.paramsCount, 0);
					if (maxFloatOffset > 0 && Shader.paramsCount > 0) {
						RSC_POINTER hashesPtr = Shader.shaderParams;
						hashesPtr.offset = maxFloatOffset + 0x10;
						XDRFile->ReadAtPointer(hashesPtr, aParamHashes.data(), 4 * Shader.paramsCount);
						for (int p = 0; p < Shader.paramsCount; p++) SwapEndian(aParamHashes[p]);
					}

					CMaterial newMat = XDrawableToDrawableGetMaterial(NULL, NULL, Shader.nameHash);
					std::string emptyStr = "";
					newMat.Set((char*)emptyStr.c_str(), CColor(255, 255, 255, 255), Shader.nameHash, 0, true, Shader.spsNameHash, Shader._f6);
					strcpy_s(newMat.shaderName, sizeof(newMat.shaderName), GetShaderName(Shader.nameHash));

					std::vector<std::string> foundDiffuseTextures;
					std::vector<std::string> foundNormalTextures;
					printf("  [Mat %d] %s\n", mat, ResolveShaderName(Shader.nameHash, Shader.spsNameHash));

					for (int param = 0; param < Shader.paramsCount; param++) {
						unsigned char pKind = (aShaderParams[param].type >> 24) & 0xFF;
						unsigned int pHash = aParamHashes[param];

						if (pKind == 0 && IsValidCpuPtr(aShaderParams[param].param)) {
							Texture.SaveVtable();
							XDRFile->ReadAtPointer(aShaderParams[param].param, &Texture, sizeof(RSC_TEXTURE_V));
							Texture.SwapData();
							Texture.ResetVtable();

							char texNameBuf[200] = { 0 };
							XDRFile->ReadStringAtPointer(Texture.GetName(), texNameBuf, 200);
							char lowerBuf[200] = { 0 };
							strcpy_s(lowerBuf, texNameBuf);
							_strlwr_s(lowerBuf);
							size_t len = strlen(lowerBuf);

							if (len > 0) {
								bool endsWithPal = (len > 4 && strcmp(lowerBuf + len - 4, "_pal") == 0);
								if (pHash == GetHashKey("TintPaletteSampler", 0) || endsWithPal) {
									newMat.SetPaletteTexture(texNameBuf);
									continue;
								}

								if (pHash == GetHashKey("DetailSampler", 0)) {
									newMat.SetExtraTexture(0, texNameBuf);
									newMat.chunkData.hdr.flags |= GTAV_FLAG_HAS_DETAIL;
									continue;
								}
								if (pHash == GetHashKey("LookupSampler", 0)) {
									newMat.SetLookupTexture(texNameBuf);
									continue;
								}
								bool isNormal = (len > 2 && strcmp(lowerBuf + len - 2, "_n") == 0) ||
									(len > 3 && strcmp(lowerBuf + len - 3, "_nm") == 0) ||
									(len > 4 && strcmp(lowerBuf + len - 4, "_nrm") == 0) ||
									strstr(lowerBuf, "bump") != nullptr || strstr(lowerBuf, "normal") != nullptr;
								bool isSpec = (len > 2 && strcmp(lowerBuf + len - 2, "_s") == 0);
								bool isHeight = (len > 2 && strcmp(lowerBuf + len - 2, "_h") == 0) || strstr(lowerBuf, "height");

								if (!isSpec && !isHeight) {
									if (isNormal) {
										foundNormalTextures.push_back(texNameBuf);
										if (foundNormalTextures.size() == 1) printf("  [Normal] tex: %s\n", texNameBuf);
									}
									else {
										foundDiffuseTextures.push_back(texNameBuf);
										if (foundDiffuseTextures.size() == 1) printf("  [Diffuse] tex: %s\n", texNameBuf);
									}
								}
								else if (isSpec) {
									newMat.SetSpecularTexture(texNameBuf);
								}
							}
						}
						else if (pKind >= 1 && IsValidCpuPtr(aShaderParams[param].param)) {
							float val[4] = { 0.0f };
							XDRFile->ReadAtPointer(aShaderParams[param].param, val, sizeof(float) * 4);
							for (int k = 0; k < 4; k++) {
								unsigned int tmp = _byteswap_ulong(*(unsigned int*)&val[k]);
								val[k] = *(float*)&tmp;
							}
							if (pHash == GetHashKey("Bumpiness", 0)) newMat.chunkData.hdr.params.bumpiness = val[0];
							else if (pHash == GetHashKey("SpecularIntensityMult", 0)) newMat.chunkData.hdr.params.specIntensity = val[0];
							else if (pHash == GetHashKey("SpecularFalloffMult", 0)) newMat.chunkData.hdr.params.specFalloff = val[0];
							else if (pHash == GetHashKey("SpecularFresnel", 0)) newMat.chunkData.hdr.params.specFresnel = val[0];
							else if (pHash == GetHashKey("HardAlphaBlend", 0)) newMat.chunkData.hdr.params.hardAlphaBlend = val[0];
							else if (pHash == GetHashKey("TintPaletteSelector", 0)) newMat.chunkData.hdr.params.tintSelector = val[0];
							else if (pHash == GetHashKey("dirtDecalMask", 0)) {
								newMat.chunkData.hdr.params.dirtMask[0] = val[0];
								newMat.chunkData.hdr.params.dirtMask[1] = val[1];
								newMat.chunkData.hdr.params.dirtMask[2] = val[2];
							}
							else if (pHash == GetHashKey("specMapIntMask", 0)) {
								newMat.chunkData.hdr.params.specMask[0] = val[0];
								newMat.chunkData.hdr.params.specMask[1] = val[1];
								newMat.chunkData.hdr.params.specMask[2] = val[2];
							}
							else if (pHash == GetHashKey("DetailSettings", 0)) {
								newMat.chunkData.hdr.flags |= GTAV_FLAG_HAS_DETAIL;
								newMat.chunkData.hdr.params.dirtMask[0] = val[0];
								newMat.chunkData.hdr.params.dirtMask[1] = val[2];
								newMat.chunkData.hdr.params.dirtMask[2] = val[3];
								newMat.chunkData.hdr.params.hardAlphaBlend = val[1];
							}
						}
					}

					if (!foundDiffuseTextures.empty()) {
						std::vector<char> primaryName(200, 0);
						strcpy_s(primaryName.data(), 200, foundDiffuseTextures[0].c_str());
						newMat.Set(primaryName.data(), CColor(255, 255, 255, 255), Shader.nameHash, 0, false, Shader.spsNameHash, Shader._f6);
						strcpy_s(newMat.shaderName, sizeof(newMat.shaderName), GetShaderName(Shader.nameHash));
						if (newMat.decalType == GTAV_MAT_TERRAIN_4LYR) {
							for (size_t layer = 1; layer < foundDiffuseTextures.size() && layer <= 3; layer++)
								newMat.SetExtraTexture((int)(layer - 1), foundDiffuseTextures[layer].c_str());
						}
					}
					else if (!foundNormalTextures.empty()) {
						std::vector<char> fallbackName(200, 0);
						strcpy_s(fallbackName.data(), 200, foundNormalTextures[0].c_str());
						newMat.Set(fallbackName.data(), CColor(255, 255, 255, 255), Shader.nameHash, 0, false, Shader.spsNameHash, Shader._f6);
						strcpy_s(newMat.shaderName, sizeof(newMat.shaderName), GetShaderName(Shader.nameHash));
					}
					if (!foundNormalTextures.empty()) {
						newMat.SetNormalTexture(foundNormalTextures[0].c_str());
						if (newMat.decalType == GTAV_MAT_TERRAIN_4LYR) {
							for (size_t layer = 1; layer < foundNormalTextures.size() && layer <= 3; layer++)
								newMat.SetExtraNormalTexture((int)(layer - 1), foundNormalTextures[layer].c_str());
						}
					}
					clump.frames[0].atomics[0].materials.push_back(newMat);
					DEL_ARRAY(aShaderParams);
				}
				DEL_ARRAY(aShadersPtrs);
				hasShaders = true;
			}
		}

		// Собираем все геометрии всех моделей в единый Atomic с применением матрицы кости (boneIdx)
		for (int i = 0; i < ModelsCollection.count; i++) {
			XDRFile->ReadAtPointer(aModelPtrs[i], &aModels[i], sizeof(RSC_MODEL));
			aModels[i].SwapData();
			if (aModels[i].geometriesCount <= 0) continue;

			uint16_t boneIdx = SwapU16(*(uint16_t*)((uint8_t*)&aModels[i] + 0x16));
			const float* boneMat = (!skelGlobalMats.empty() && boneIdx < skelNumBones) ? &skelGlobalMats[boneIdx * 16] : nullptr;

			aGeometryPtrs = new RSC_POINTER[aModels[i].geometriesCount];
			aGeometries = new RSC_GEOMETRY[aModels[i].geometriesCount];
			XDRFile->ReadAtPointer(aModels[i].geometriesList, aGeometryPtrs, 4 * aModels[i].geometriesCount);
			for (int j = 0; j < aModels[i].geometriesCount; j++) SwapEndian(aGeometryPtrs[j]);

			aSMappings = new unsigned short[aModels[i].shaderMappingsCount];
			XDRFile->ReadAtPointer(aModels[i].shaderMappings, aSMappings, 2 * aModels[i].shaderMappingsCount);
			for (int j = 0; j < aModels[i].shaderMappingsCount; j++) SwapEndian(aSMappings[j]);
			for (int k = 0; k < aModels[i].geometriesCount; k++) {
				XDRFile->ReadAtPointer(aGeometryPtrs[k], &aGeometries[k], sizeof(RSC_GEOMETRY));
				aGeometries[k].SwapData();
				CRageGeometry geom = XDrawableToDrawableGetGeometry(XDRFile, &aGeometries[k], aSMappings[k]);
				// Применяем только смещение кости (translation) без поворота позы скелета
				if (boneMat && geom.vertexBuffer && geom.vertexCount > 0) {
					RSC_VERTEXBUFFER vbTmp;
					XDRFile->ReadAtPointer(aGeometries[k].vertexBuffers[0], &vbTmp, sizeof(RSC_VERTEXBUFFER));
					vbTmp.SwapData();
					uint32_t stride = vbTmp.vertexSize;
					if (stride >= 12 && stride <= 256) {
						for (UINT v = 0; v < geom.vertexCount; v++) {
							unsigned char* vPtr = (unsigned char*)geom.vertexBuffer + v * stride;
							float px = SwapF32(*(uint32_t*)(vPtr + 0));
							float py = SwapF32(*(uint32_t*)(vPtr + 4));
							float pz = SwapF32(*(uint32_t*)(vPtr + 8));

							float tx = px - boneMat[12];
							float ty = py - boneMat[13];
							float tz = pz - boneMat[14];

							float nx = tx * boneMat[0] + ty * boneMat[1] + tz * boneMat[2];
							float ny = tx * boneMat[4] + ty * boneMat[5] + tz * boneMat[6];
							float nz = tx * boneMat[8] + ty * boneMat[9] + tz * boneMat[10];

							*(uint32_t*)(vPtr + 0) = SwapU32(*(uint32_t*)&nx);
							*(uint32_t*)(vPtr + 4) = SwapU32(*(uint32_t*)&ny);
							*(uint32_t*)(vPtr + 8) = SwapU32(*(uint32_t*)&nz);
						}

					}
				}

				clump.frames[0].atomics[0].geometries.push_back(geom);
			}
			DEL_ARRAY(aGeometryPtrs);
			DEL_ARRAY(aGeometries);
			DEL_ARRAY(aSMappings);
		}
		if (!hasShaders || clump.frames[0].atomics[0].materials.empty() ||
			clump.frames[0].atomics[0].materials.size() < clump.frames[0].atomics[0].meshHeader.numMeshes) {
			clump.frames[0].atomics[0].materials.push_back(XDrawableToDrawableGetMaterial(NULL, NULL, -1));
		}

		clump.frames[0].atomics[0].BuildMeshes(0);

		//XDrawableConvertInternalTexDict(XDRFile, &ShaderGroup, name);
		if (!clump.frames.empty() && !clump.frames[0].atomics.empty() &&
			clump.frames[0].atomics[0].totalNumVertex > 0 && clump.frames[0].atomics[0].positions) {
			Vector3 realMin(1e9f, 1e9f, 1e9f);
			Vector3 realMax(-1e9f, -1e9f, -1e9f);
			for (UINT v = 0; v < clump.frames[0].atomics[0].totalNumVertex; v++) {
				Vector3 p = clump.frames[0].atomics[0].positions[v];
				if (p.x < realMin.x) realMin.x = p.x;
				if (p.y < realMin.y) realMin.y = p.y;
				if (p.z < realMin.z) realMin.z = p.z;
				if (p.x > realMax.x) realMax.x = p.x;
				if (p.y > realMax.y) realMax.y = p.y;
				if (p.z > realMax.z) realMax.z = p.z;
			}
			Vector3 realCenter(
				(realMin.x + realMax.x) * 0.5f,
				(realMin.y + realMax.y) * 0.5f,
				(realMin.z + realMax.z) * 0.5f
			);
			float maxDistSq = 0.0f;
			for (UINT v = 0; v < clump.frames[0].atomics[0].totalNumVertex; v++) {
				Vector3 p = clump.frames[0].atomics[0].positions[v];
				float dx = p.x - realCenter.x;
				float dy = p.y - realCenter.y;
				float dz = p.z - realCenter.z;
				float dSq = dx * dx + dy * dy + dz * dz;
				if (dSq > maxDistSq) maxDistSq = dSq;
			}
			float realRadius = sqrtf(maxDistSq) + 1.0f;

			DrawableHeader->aabbMin.x = realMin.x; DrawableHeader->aabbMin.y = realMin.y; DrawableHeader->aabbMin.z = realMin.z;
			DrawableHeader->aabbMax.x = realMax.x; DrawableHeader->aabbMax.y = realMax.y; DrawableHeader->aabbMax.z = realMax.z;
			DrawableHeader->center.x = realCenter.x; DrawableHeader->center.y = realCenter.y; DrawableHeader->center.z = realCenter.z;
			DrawableHeader->center.w = realRadius;

			clump.frames[0].atomics[0].bsphere.center = realCenter;
			clump.frames[0].atomics[0].bsphere.radius = realRadius;
		}
		GenerateConvertCollision(XDRFile, colName, nameHash, &clump, DrawableHeader, bEmpty, isFrag);
		strcat(name, (nLodLevel < 4) ? ((nLodLevel < 3) ? ((nLodLevel < 2) ? "" : "+med") : "+low") : "+vlow");
		strcat(name, ".dff");
		RwStream* dff = gtaRwStreamOpen(rwSTREAMFILENAME, rwSTREAMWRITE, name);
		clump.Write(dff);
		gtaRwStreamClose(dff, NULL);
		for (size_t i = 0; i < clump.frames.size(); i++)
		{
			if (!clump.frames[i].atomics.empty())
			{
				for (size_t j = 0; j < clump.frames[i].atomics[0].geometries.size(); j++)
				{
					DEL_ARRAY(clump.frames[i].atomics[0].geometries[j].indexBuffer);
					DEL_ARRAY(clump.frames[i].atomics[0].geometries[j].vertexBuffer);
				}
			}
		}

		DEL_ARRAY(aModelPtrs);
		DEL_ARRAY(aModels);
	}
}

void XDrawableConvertToDFF(char* fileName)
{
	char nameHash[1024];
	char name[1024];
	char modelName[1024];
	char colName[1024];
	_splitpath(fileName, NULL, NULL, modelName, NULL);
	strcpy(name, fileName);
	strcpy(colName, fileName);
	if (strrchr(name, '\\')) strrchr(name, '\\')[1] = '\0';
	unsigned int hash = GetHashKey(modelName, 0);
	gDFFs.push_back(hash);
	sprintf(nameHash, "%X", hash);
	//sprintf(nameHash, "%s", modelName);
	strcat(name, nameHash);
	printf("%s\n", modelName);
	unsigned int len = strlen(name);
	CResource XDRFile(fileName);
	RSC_DRAWABLE DrawableHeader;
	DrawableHeader = XDrawableReadHeader(&XDRFile);
	if (DrawableHeader._pad80[3].dataType == 5) {
		DrawableHeader.pBounds = DrawableHeader._pad80[3];
	}
	if (!IsValidCpuPtr(DrawableHeader.pModelCollection[0]) && !IsValidCpuPtr(DrawableHeader.pModelCollection[1])) {
		printf("  [SKIPPED XDR] %s (%s): no geometry\n", modelName, nameHash);
		return;
	}
	ConvertXDrawableSectionToDFF(&XDRFile, &DrawableHeader, nameHash, name, modelName, colName, fileName, false);
}

void XFragTypeConvertToDFF(char* fileName)
{
	char nameHash[1024];
	char name[1024];
	char modelName[1024];
	char colName[1024];
	_splitpath(fileName, NULL, NULL, modelName, NULL);
	strcpy(name, fileName);
	strcpy(colName, fileName);
	if (strrchr(name, '\\')) strrchr(name, '\\')[1] = '\0';
	unsigned int hash = GetHashKey(modelName, 0);
	gDFFs.push_back(hash);
	sprintf(nameHash, "%X", hash);
	strcat(name, nameHash);
	printf("[XFT] %s -> %s\n", modelName, nameHash);

	CResource XFTFile(fileName);
	RSC_FRAGTYPE FragHeader;
	XFTFile.ReadCpu(&FragHeader, sizeof(RSC_FRAGTYPE));
	FragHeader.SwapData();

	RSC_DRAWABLE DrawableHeader;
	memset(&DrawableHeader, 0, sizeof(RSC_DRAWABLE));
	bool foundDrawable = false;

	RSC_DRAWABLE RootDrawable;
	memset(&RootDrawable, 0, sizeof(RSC_DRAWABLE));
	if (IsValidCpuPtr(FragHeader.drawable)) {
		RootDrawable = XDrawableReadHeaderAtPtr(&XFTFile, FragHeader.drawable);
		DrawableHeader = RootDrawable;
		if (IsValidCpuPtr(DrawableHeader.pShaders) &&
			(IsValidCpuPtr(DrawableHeader.pModelCollection[0]) || IsValidCpuPtr(DrawableHeader.pModelCollection[1]))) {
			foundDrawable = true;
		}
	}

	if (IsValidCpuPtr(FragHeader.fragData)) {
		RSC_FRAG_DATA fd;
		XFTFile.ReadAtPointer(FragHeader.fragData, &fd, sizeof(RSC_FRAG_DATA));
		fd.SwapData();
		if (IsValidCpuPtr(fd.childsData)) {
			uint32_t cdBuf[56] = { 0 };
			XFTFile.ReadAtPointer(fd.childsData, cdBuf, sizeof(cdBuf));

			RSC_POINTER compPtr = *(RSC_POINTER*)&cdBuf[49]; // +0xC4
			SwapEndian(compPtr);

			if (!foundDrawable) {
				RSC_POINTER childsArrPtr = *(RSC_POINTER*)&cdBuf[46]; // +0xB8
				SwapEndian(childsArrPtr);
				uint8_t childCount = (SwapU32(cdBuf[51]) >> 24) & 0xFF; // +0xCC
				if (childCount == 0 || childCount > 64) childCount = 1;

				if (IsValidCpuPtr(childsArrPtr)) {
					std::vector<RSC_POINTER> childPtrs(childCount);
					XFTFile.ReadAtPointer(childsArrPtr, childPtrs.data(), childCount * sizeof(RSC_POINTER));
					for (uint8_t c = 0; c < childCount; c++) {
						SwapEndian(childPtrs[c]);
						if (!IsValidCpuPtr(childPtrs[c])) continue;
						uint32_t chBuf[40] = { 0 };
						XFTFile.ReadAtPointer(childPtrs[c], chBuf, sizeof(chBuf));
						RSC_POINTER chDrawPtr = *(RSC_POINTER*)&chBuf[36]; // +0x90
						SwapEndian(chDrawPtr);
						if (IsValidCpuPtr(chDrawPtr)) {
							RSC_DRAWABLE chDraw = XDrawableReadHeaderAtPtr(&XFTFile, chDrawPtr);
							// Если у дочернего fragDrawable нет своего pShaders, берём общий pShaders из корневого drawable
							if (!IsValidCpuPtr(chDraw.pShaders) && IsValidCpuPtr(RootDrawable.pShaders)) {
								chDraw.pShaders = RootDrawable.pShaders;
							}
							if (IsValidCpuPtr(chDraw.pShaders) &&
								(IsValidCpuPtr(chDraw.pModelCollection[0]) || IsValidCpuPtr(chDraw.pModelCollection[1]))) {
								DrawableHeader = chDraw;
								foundDrawable = true;
								break;
							}
						}
					}
				}
			}

			if (IsValidCpuPtr(compPtr)) {
				DrawableHeader.pBounds = compPtr;
			}
		}
	}

	if (foundDrawable) {
		XDrawableDebugHeader(&DrawableHeader);
		ConvertXDrawableSectionToDFF(&XFTFile, &DrawableHeader, nameHash, name, modelName, colName, fileName, false, true);
	}
	else {
		printf("  [SKIPPED XFT] %s (%s): no valid drawable/shaders\n", modelName, nameHash);
	}
}

void XDrawableDictionaryConvertToDFF(char* fileName)
{
	char nameHash[1024];
	char name[1024];
	char modelName[1024];
	char colName[1024];
	_splitpath(fileName, NULL, NULL, modelName, NULL);
	strcpy(colName, fileName);
	printf("%s\n", modelName);

	CResource XDDFile(fileName);

	RSC_DRAWABLEDICTIONARY DrawableDictHeader;
	XDDFile.ReadCpu(&DrawableDictHeader, sizeof(RSC_DRAWABLEDICTIONARY));
	DrawableDictHeader.SwapData();
	RSC_POINTER* drawablePtrs = new RSC_POINTER[DrawableDictHeader.drawablePtrs.count];
	unsigned int* hashes = new unsigned int[DrawableDictHeader.drawablePtrs.count];
	XDDFile.ReadAtPointer(DrawableDictHeader.hashPtrs.listOffset, hashes, 4 * DrawableDictHeader.drawablePtrs.count);
	XDDFile.ReadAtPointer(DrawableDictHeader.drawablePtrs.listOffset, drawablePtrs, 4 * DrawableDictHeader.drawablePtrs.count);

	for (int i = 0; i < DrawableDictHeader.drawablePtrs.count; i++)
	{
		SwapEndian(hashes[i]);
		SwapEndian(drawablePtrs[i]);

		strcpy(name, fileName);
		if (strrchr(name, '\\')) strrchr(name, '\\')[1] = '\0';

		gDFFs.push_back(hashes[i]);
		sprintf(nameHash, "%X", hashes[i]);
		HashedName hn;
		strcpy(hn.name, nameHash);
		hn.hash = hashes[i];
		hashNames.push_back(hn);
		strcat(name, nameHash);

		RSC_DRAWABLE DrawableHeader;
		DrawableHeader = XDrawableReadHeaderAtPtr(&XDDFile, drawablePtrs[i]);
		XDrawableDebugHeader(&DrawableHeader);
		ConvertXDrawableSectionToDFF(&XDDFile, &DrawableHeader, nameHash, name, nameHash, colName, fileName, true);
	}
	DEL_ARRAY(drawablePtrs);
	DEL_ARRAY(hashes);
}