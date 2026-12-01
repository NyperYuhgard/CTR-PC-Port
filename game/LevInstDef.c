#include <common.h>


#if defined(__LP64__)
void LOAD_NativeRestoreInstDefPtrArray(struct Level *lev);
#endif

void LevInstDef_UnPack(struct mesh_info *ptr_mesh_info)
{
	// NOTE(aalhendi): ASM-verified NTSC-U 926 0x8003116c-0x80031268.
	int i;
	int numQuadBlock;
	struct QuadBlock *ptrQuadBlockArray;
	struct QuadBlock *qbCurr;
	struct InstDef **visInstSrc;
	struct Level *level1;

	numQuadBlock = ptr_mesh_info ? ptr_mesh_info->numQuadBlock : 0;
	ptrQuadBlockArray = ptr_mesh_info ? ptr_mesh_info->ptrQuadBlockArray : NULL;

#if !defined(__LP64__)
	// loop through all quadblocks
	for (i = 0; i < numQuadBlock; i++)
	{
		qbCurr = &ptrQuadBlockArray[i];

		if ((qbCurr->pvs != 0) && (qbCurr->pvs->visInstSrc != 0))
		{
			// loop through all instance pointers visible on quadblock
			for (visInstSrc = (struct InstDef **)qbCurr->pvs->visInstSrc; visInstSrc[0] != NULL; visInstSrc++)
			{
				visInstSrc[0] = (struct InstDef *)visInstSrc[0]->ptrInstance;
			}
		}
	}
#endif

	level1 = sdata->gGT->level1;
#if defined(__LP64__)
	if (level1 != NULL) LOAD_NativeRestoreInstDefPtrArray(level1);
#endif

	if (level1 != NULL && level1->ptrInstDefPtrArray != NULL)
	{
		// loop through all instDef pointers in the LEV
		for (visInstSrc = level1->ptrInstDefPtrArray; visInstSrc[0] != NULL; visInstSrc++)
		{
			if (visInstSrc[0] != NULL)
				visInstSrc[0] = (struct InstDef *)visInstSrc[0]->ptrInstance;
		}
	}
}


void LevInstDef_RePack(struct mesh_info *ptr_mesh_info, int boolAdvHub)
{
	// NOTE(aalhendi): ASM-verified NTSC-U 926 0x80031268-0x800313c8.
	int i;
	int numQuadBlock;
	struct QuadBlock *ptrQuadBlockArray;
	struct QuadBlock *qbCurr;
	struct Instance **visInstSrc;
	struct Level *level1;
	struct Thread *th;

	numQuadBlock = ptr_mesh_info ? ptr_mesh_info->numQuadBlock : 0;
	ptrQuadBlockArray = ptr_mesh_info ? ptr_mesh_info->ptrQuadBlockArray : NULL;

#if !defined(__LP64__)
	// loop through all quadblocks
	for (i = 0; i < numQuadBlock; i++)
	{
		qbCurr = &ptrQuadBlockArray[i];

		if ((qbCurr->pvs != 0) && (qbCurr->pvs->visInstSrc != 0))
		{
			// loop through all instance pointers visible on quadblock
			for (visInstSrc = qbCurr->pvs->visInstSrc; visInstSrc[0] != NULL; visInstSrc++)
			{
				visInstSrc[0] = (struct Instance *)visInstSrc[0]->instDef; // maybe `visInstSrc[0]->instDef->ptrInstance`?
			}
		}
	}
#endif

	level1 = sdata->gGT->level1;

	if (level1 != NULL && level1->ptrInstDefPtrArray != NULL)
	{
		// loop through all instDef pointers in the LEV
		for (visInstSrc = (struct Instance **)level1->ptrInstDefPtrArray; visInstSrc[0] != NULL; visInstSrc++)
		{
			struct Instance *inst = visInstSrc[0];
			if (inst == NULL) continue;
#if defined(__LP64__)
			{
				struct JitPool *ip = &sdata->gGT->JitPools.instance;
				uintptr_t lo = (uintptr_t)ip->ptrPoolData;
				uintptr_t hi = lo + (uintptr_t)ip->poolSize;
				if ((uintptr_t)inst < lo || (uintptr_t)inst >= hi || ((uintptr_t)inst & 7) != 0)
				{
					/* Not an Instance from the pool: array slot was never unpacked or is corrupt. */
					fprintf(stderr, "[CTR Native] LevInstDef_RePack: slot %d has non-pool pointer %p (pool %p..%p), skipping\n",
					        (int)(visInstSrc - (struct Instance **)level1->ptrInstDefPtrArray), (void *)inst, (void *)lo, (void *)hi);
					continue;
				}
			}
#endif
			struct InstDef *instDef = inst->instDef;

			// if on adv hub
			if (boolAdvHub != 0)
			{
				// kill thread if it exists
				th = inst->thread;
				if (!CTR_BAD_PTR(th) && (((uintptr_t)th & 3) == 0))
					th->flags |= 0x800;

				// erase instance in pool
				LIST_AddFront(&sdata->gGT->JitPools.instance.free, (struct Item *)inst);
			}

			// go back to instDef
			visInstSrc[0] = (struct Instance *)instDef;
		}
	}

	PROC_CheckAllForDead();
}
