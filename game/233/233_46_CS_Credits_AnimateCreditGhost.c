#include <common.h>

// NOTE(aalhendi): ASM-verified NTSC-U 926 0x800b8668-0x800b8810
void CS_Credits_AnimateCreditGhost(struct Instance *dst, struct Instance *src, int index)
{
	struct CreditsObj *co = &creditsBSS.creditsObj;

	dst->animFrame = src->animFrame;
	dst->animIndex = src->animIndex;

	dst->matrix = src->matrix;

	s16 scale = 0x1000 + (index + 1) * 300;

	dst->scale[0] = scale;
	dst->scale[1] = scale;
	dst->scale[2] = scale;

	dst->flags &= ~0x80;
	if (dst->model == NULL)
		dst->flags |= 0x80;

	dst->alphaScale = (index + 1) * 630;

#if defined(CTR_NATIVE)
	// Retail packs Model/ModelHeader copies into 0x18/0x80-byte slots as raw
	// 32-bit ints. Native structs are larger (64-bit pointers), so use real
	// storage and copy whole structs.
	enum { GHOST_MAX_HEADERS = 8 };
	static struct Model s_ghostModel[5];
	static struct ModelHeader s_ghostHeaders[5][GHOST_MAX_HEADERS];

	if (index < 0 || index >= 5 || src->model == NULL)
		return;

	struct Model *localModel = &s_ghostModel[index];
	struct Model *srcModel = src->model;
	*localModel = *srcModel;
	dst->model = localModel;

	int n = srcModel->numHeaders;
	if (n > GHOST_MAX_HEADERS)
		n = GHOST_MAX_HEADERS;
	localModel->headers = s_ghostHeaders[index];
	for (int i = 0; i < n; i++)
		s_ghostHeaders[index][i] = srcModel->headers[i];
	return;
#else
	struct Model *localModel = (struct Model *)co->data_0x18_0x5[index].data;
	dst->model = localModel;

	struct Model *srcModel = src->model;
	int *dstModelInts = (int *)localModel;
	int *srcModelInts = (int *)srcModel;
	dstModelInts[0] = srcModelInts[0];
	dstModelInts[1] = srcModelInts[1];
	dstModelInts[2] = srcModelInts[2];
	dstModelInts[3] = srcModelInts[3];
	dstModelInts[4] = srcModelInts[4];
	dstModelInts[5] = srcModelInts[5];

	localModel->headers = (struct ModelHeader *)co->data_0x80_0x5[index].data;

	s16 srcNumHeaders = srcModel->numHeaders;
	if (srcNumHeaders > 0)
	{
		struct ModelHeader *dstHeaders = localModel->headers;
		struct ModelHeader *srcHeaders = srcModel->headers;

		for (int i = 0; i < srcNumHeaders; i++)
		{
			int *d = (int *)&dstHeaders[i];
			int *s = (int *)&srcHeaders[i];
			d[0] = s[0];
			d[1] = s[1];
			d[2] = s[2];
			d[3] = s[3];
			d[4] = s[4];
			d[5] = s[5];
			d[6] = s[6];
			d[7] = s[7];
			d[8] = s[8];
			d[9] = s[9];
			d[10] = s[10];
			d[11] = s[11];
			d[12] = s[12];
			d[13] = s[13];
			d[14] = s[14];
			d[15] = s[15];
		}
	}
#endif
}
