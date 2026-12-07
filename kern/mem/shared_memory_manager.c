#include <inc/memlayout.h>
#include "shared_memory_manager.h"

#include <inc/mmu.h>
#include <inc/error.h>
#include <inc/string.h>
#include <inc/assert.h>
#include <inc/queue.h>
#include <inc/syscall.h>
#include <inc/environment_definitions.h>
#include <kern/cpu/cpu.h>
#include <kern/proc/user_environment.h>
#include "kheap.h"
#include "memory_manager.h"

void free_share(struct Share *ptrShare);
struct Share *alloc_share(int32 ownerID, char *shareName, uint32 size,
		uint8 isWritable);

/************************************************************************************/
//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//
// TODO: [PROJECT'26.IM#6] SHARED MEMORY - [0] GIVEN FUNCTIONS
//===========================
// [1] INITIALIZE SHARES:
//===========================
// Initialize the list and the corresponding lock
void sharing_init() {
#if USE_KHEAP
	LIST_INIT(&AllShares.shares_list);
	init_kspinlock(&AllShares.shareslock, "shares lock");
	// init_sleeplock(&AllShares.sharessleeplock, "shares sleep lock");
#else
	panic("not handled when KERN HEAP is disabled");
#endif
}
//===========================
// [2] Allocate ShareHandle:
//===========================
// Allocate ShareHandle object from the local storage of the given env
// Return:
//	a) if found: new ShareHandle object
//	b) else: NULL
struct ShareHandle *allocate_share_handle(struct Env *e) {
	struct ShareHandle *handle = LIST_FIRST(&(e->__fshl__));
	if (handle == NULL)
		return NULL;
	LIST_REMOVE(&(e->__fshl__), handle);
	return handle;
}
//===========================
// [3] Free ShareHandle:
//===========================
// Free ShareHandle object by adding it to the local storage of the given env
void free_share_handle(struct Env *e, struct ShareHandle *shareHandle) {
	if (shareHandle == NULL)
		return;
	memset(shareHandle, 0, sizeof(struct ShareHandle));
	LIST_INSERT_HEAD(&(e->__fshl__), shareHandle);
}
//=========================
// [4] Find Share Object:
//=========================
// Search for the given shared object in the "shareHandles" of the owner env
// Return:
//	a) if found: ID of the shared object
//	b) else: E_SHARED_MEM_NOT_EXISTS
int find_share(int32 ownerID, char *name) {
#if USE_KHEAP
	struct Env *ownerEnv;
	envid2env(ownerID, &ownerEnv, 0);

	int ret = E_SHARED_MEM_NOT_EXISTS;
	struct ShareHandle *shrHandle = NULL;
	acquire_kspinlock(&(ownerEnv->shareHandles.handleslock));
	{
		LIST_FOREACH(shrHandle, &(ownerEnv->shareHandles.share_handles_list),
				ShareHandle)
		{
			// cprintf("shared var name = %s compared with %s\n", name, shr->name);
			if (strcmp(name, shrHandle->name) == 0) {
				// cprintf("%s found\n", name);
				ret = shrHandle->ID;
				break;
			}
		}
	}
	release_kspinlock(&(ownerEnv->shareHandles.handleslock));
	return ret;
#else
	panic("not handled when KERN HEAP is disabled");
#endif
}
/************************************************************************************/

//==================================================================================//
//============================ REQUIRED FUNCTIONS ==================================//
//==================================================================================//
//=====================================
// [1] Alloc & Initialize Share Object:
//=====================================
// Allocates a new shared object and initialize its member
// It dynamically creates the "framesStorage"
// Return: allocatedObject (pointer to struct Share) passed by reference
struct Share *alloc_share(int32 ownerID, char *shareName, uint32 size,
		uint8 isWritable) {
	// TODO: [PROJECT'26.IM#6] SHARED MEMORY - [1] alloc_share
	// Your code is here
	// Comment the following line
	// panic("alloc_share() is not implemented yet...!!");

	// ha7gz el share object
	struct Share *MariamShareObj = kmalloc(sizeof(struct Share));
	if (MariamShareObj == NULL) {
		return NULL; // mfesh makan
	}
	// amla el data
	MariamShareObj->ownerID = ownerID;
	strlcpy(MariamShareObj->name, shareName, NAMELEN);
	MariamShareObj->size = size;
	MariamShareObj->isWritable = isWritable;
	MariamShareObj->references = 1;
	// el id
	MariamShareObj->ID = (int32) ((uint32) MariamShareObj & 0x7FFFFFFF);

	// kam page ana mehtagha
	uint32 aaddelpages = ROUNDUP(size, PAGE_SIZE) / PAGE_SIZE;

	// ha7gz el frameStorage
	MariamShareObj->framesStorage = kmalloc(
			aaddelpages * sizeof(struct FrameInfo *));
	if (MariamShareObj->framesStorage == NULL) {
		// lazm afree al share 3shan mtb2ash leak
		kfree(MariamShareObj);
		return NULL;
	}
	// b initialize el frameStorage be zeros
	memset(MariamShareObj->framesStorage, 0,
			aaddelpages * sizeof(struct FrameInfo *));

	return MariamShareObj;
}

//=========================
// [2] Create Share Object:
//=========================
int create_shared_object(int32 ownerID, char *shareName, uint32 size,
		uint8 isWritable, void *virtual_address) {
	// TODO: [PROJECT'26.IM#6] SHARED MEMORY - [4] create_shared_object
	// Your code is here
	// Comment the following line
	// panic("create_shared_object() is not implemented yet...!!");

	struct Env *myenv = get_cpu_proc(); // The calling environment

	// law el share dah mawgod abl kda
	if (find_share(ownerID, shareName) != E_SHARED_MEM_NOT_EXISTS) {
		return E_SHARED_MEM_EXISTS;
	}

	uint32 aaddelpages = ROUNDUP(size, PAGE_SIZE) / PAGE_SIZE;
	if ((uint32) LIST_SIZE(&MemFrameLists.free_frame_list) < aaddelpages) {
		return E_NO_SHARE;
	}

	// b3ml el share object
	struct Share *mariomaPtrShare = alloc_share(ownerID, shareName, size,
			isWritable);
	if (mariomaPtrShare == NULL) {
		return E_NO_SHARE;
	}

	// Add el shareObj l el shares_list
	acquire_kspinlock(&AllShares.shareslock);
	LIST_INSERT_HEAD(&AllShares.shares_list, mariomaPtrShare);
	release_kspinlock(&AllShares.shareslock);

	// b7gz handle fady mn el env
	struct ShareHandle *marioma_shareHandle = allocate_share_handle(myenv);

	// lw failed
	if (marioma_shareHandle == NULL) {

		acquire_kspinlock(&AllShares.shareslock);
		LIST_REMOVE(&AllShares.shares_list, mariomaPtrShare);
		release_kspinlock(&AllShares.shareslock);

		kfree(mariomaPtrShare->framesStorage);
		kfree(mariomaPtrShare);
		return E_NO_SHARE_HANDLE;
	}
	// lw success
	// b initialize el handle

	strlcpy(marioma_shareHandle->name, shareName, NAMELEN);
	marioma_shareHandle->ID = mariomaPtrShare->ID;
	mariomaPtrShare->handle = marioma_shareHandle;

	// b allocate el frames
	for (uint32 i = 0; i < aaddelpages; i++) {
		struct FrameInfo *mariamFrame = NULL;
		allocate_frame(&mariamFrame); // lw mafesh mkan fe el ram el kernal byt panic gwa el function
		// b7to fe el frameStorage 3shan el app etani y3rf yesta5demha ba3dein
		mariomaPtrShare->framesStorage[i] = mariamFrame;
	}

	uint32 virAdd = (uint32) virtual_address;
	// b map el frames
	for (uint32 i = 0; i < aaddelpages; i++) {
		map_frame(myenv->env_page_directory, mariomaPtrShare->framesStorage[i],
				virAdd, PERM_USER | PERM_WRITEABLE);
		virAdd += PAGE_SIZE;
	}

	// Add el shareHandle fe el shareHandles
	acquire_kspinlock(&(myenv->shareHandles.handleslock));
	LIST_INSERT_HEAD(&(myenv->shareHandles.share_handles_list),
			marioma_shareHandle);
	release_kspinlock(&(myenv->shareHandles.handleslock));

	return mariomaPtrShare->ID;
}

//==============================
// [3] Get Info of Share Object:
//==============================
int get_share_info(int32 ownerID, char *shareName, int *size) {
	// TODO: [PROJECT'26.IM#6] SHARED MEMORY - [2] get_share_info
	// Your code is here
	// Comment the following line
	// panic("get_share_info() is not implemented yet...!!");

	// hashoof el owner env mawgood wala la
	struct Env *Mariam_OwnerEnv = NULL;

	if (envid2env(ownerID, &Mariam_OwnerEnv, 0) != 0) {
		*size = 0;
		return E_SHARED_MEM_NOT_EXISTS;
	}

	acquire_kspinlock(&(Mariam_OwnerEnv->shareHandles.handleslock));

	int MariamID = E_SHARED_MEM_NOT_EXISTS;
	struct ShareHandle *MariamHandle = NULL;
	LIST_FOREACH(MariamHandle,
			&(Mariam_OwnerEnv->shareHandles.share_handles_list), ShareHandle) {
		if (strcmp(MariamHandle->name, shareName) == 0) {
			MariamID = MariamHandle->ID;
			break;
		}
	}

	release_kspinlock(&(Mariam_OwnerEnv->shareHandles.handleslock));

	if (MariamID == E_SHARED_MEM_NOT_EXISTS) {
		*size = 0;
		return E_SHARED_MEM_NOT_EXISTS;
	}

	struct Share *MariomaPtrShare = (struct Share *) ((uint32) MariamID
			| 0x80000000);

	*size = MariomaPtrShare->size;
	return MariamID;
}

//======================
// [4] Get Share Object:
//======================
int get_shared_object(int shareID, void *virtual_address) {
	// TODO: [PROJECT'26.IM#6] SHARED MEMORY - [6] get_shared_object
	// Your code is here
	// Comment the following line
	// panic("get_shared_object() is not implemented yet...!!");

	struct Env *myenv = get_cpu_proc(); // The calling environment

	// brg3 el bit 3shan ageb 3enwan el share object
	uint32 S_VA = (uint32) shareID | 0x80000000;

	if (S_VA < KERNEL_HEAP_START || S_VA >= kheapPageAllocBreak
			|| kheap_physical_address(S_VA) == 0
			|| kheap_physical_address(S_VA) == 0) {
		return E_SHARED_MEM_NOT_EXISTS;
	}

	struct Share *mariamShare = (struct Share *) S_VA;
	if (mariamShare->ID != shareID) {
		return E_SHARED_MEM_NOT_EXISTS;
	}
	int per = PERM_USER;
	if (mariamShare->isWritable) {
		per |= PERM_WRITEABLE;
	}

	uint32 virAdd = (uint32) virtual_address;

	uint32 aaddelpages = ROUNDUP((uint32 )mariamShare->size,
			PAGE_SIZE) / PAGE_SIZE;
	for (uint32 i = 0; i < aaddelpages; i++) {
		struct FrameInfo *frame = mariamShare->framesStorage[i];
		map_frame(myenv->env_page_directory, frame, virAdd, per);
		virAdd += PAGE_SIZE;
	}

	acquire_kspinlock(&AllShares.shareslock);
	mariamShare->references++;
	release_kspinlock(&AllShares.shareslock);

	return 0;
}

//==================================================================================//
//============================== BONUS FUNCTIONS ===================================//
//==================================================================================//
//=========================
// [1] Delete Share Object:
//=========================
// delete the given shared object from the "shares_list"
// it should free its framesStorage and the share object itself
void free_share(struct Share *ptrShare) {
	// TODO: [PROJECT'26.BONUS#4] EXIT #2 - [4] free_share
	// Your code is here
	// Comment the following line
	panic("free_share() is not implemented yet...!!");
}

//=========================
// [2] Free Share Object:
//=========================
int delete_shared_object(struct Env *e, int shareID, void *startVA) {
	// TODO: [PROJECT'26.BONUS#4] EXIT #2 - [5] delete_shared_object
	// Your code is here
	// Comment the following line
	panic("delete_shared_object() is not implemented yet...!!");
}
